// =============================================================================
//  fuzzy_sugeno.h  -  Mesin FIS Sugeno orde nol (tabel-terdorong, dari file .fis)
//
//  Dipakai bersama oleh sketch uji (uji_fuzzy_esp32.ino) dan nanti kode kendali akhir.
//  Aturan dan parameter TIDAK ditulis tangan: semuanya ada di fis_data.h yang dibuat
//  otomatis dari tiga file .fis (lihat tools/buat_fis_data.py).
//
//  Metode (sama dengan file .fis):  DAN = perkalian (prod), implikasi = prod,
//  agregasi = sum, defuzzifikasi = rata-rata terbobot (wtaver):
//        z = sum(w_i * c_i) / sum(w_i),  w_i = prod_j mu_ij(x_j)
//  Perhitungan memakai double (sama dengan MATLAB) agar selisih keluaran MATLAB-ESP32
//  hanya berasal dari pembulatan cetak, bukan dari presisi.
// =============================================================================
#pragma once
#include <math.h>
#include <stdint.h>

#define FIS_MAX_IN   3
#define FIS_MAX_MF   3
#define FIS_MAX_OUT  2
#define FIS_MAX_RULE 27

struct Trap { double a, b, c, d; };           // trapmf [a b c d]

struct FisSpec {
  const char* nama;
  uint8_t nIn, nOut, nRule;
  double  lo[FIS_MAX_IN], hi[FIS_MAX_IN];     // Range tiap masukan
  uint8_t nMf[FIS_MAX_IN];
  Trap    mf[FIS_MAX_IN][FIS_MAX_MF];
  uint8_t nOutMf[FIS_MAX_OUT];
  double  konst[FIS_MAX_OUT][FIS_MAX_MF];     // konstanta keluaran
  uint8_t rIn[FIS_MAX_RULE][FIS_MAX_IN];      // aturan: indeks MF masukan (1..), 0 = tidak dipakai
  uint8_t rOut[FIS_MAX_RULE][FIS_MAX_OUT];    // aturan: indeks konstanta keluaran (1..)
};

#include "fis_data.h"                         // FIS_KIPAS, FIS_IRIGASI, FIS_FERTIGASI

// ---------------------------------------------------------------------------
//  Parameter logika pengolah keluaran (keputusan rancangan; ubah di sini saja)
// ---------------------------------------------------------------------------
const double K_IRIGASI_S_PER_Z = 0.2;   // persamaan (3.8): t = k * z  -> z = 100 memberi 20 s untuk P2
const double RASIO_P1_P2       = 0.5;   // durasi P1 = 0,5 x durasi P2 (debit P1 lebih besar)
const double MIN_POMPA_S       = 5.0;   // waktu pompa di bawah ini diabaikan (di bawah rentang uji debit)
const double DUTY_KIPAS_MIN    = 40.0;  // % ; z = 0 -> kipas mati, selain itu duty = maks(z, nilai ini)
const int    PWM_BIT           = 8;     // resolusi PWM kipas (persamaan 2.16)

// ---------------------------------------------------------------------------
//  Fungsi keanggotaan trapesium (semantik sama dengan trapmf MATLAB, termasuk bahu a=b / c=d)
// ---------------------------------------------------------------------------
inline double trapmf(double x, const Trap& t) {
  if (x < t.a || x > t.d) return 0.0;
  if (x < t.b) return (x - t.a) / (t.b - t.a);   // x>=a dan x<b -> b>a, aman dari pembagian nol
  if (x <= t.c) return 1.0;                       // dataran (juga bahu a=b dan c=d)
  return (t.d - x) / (t.d - t.c);                 // x>c dan x<=d -> d>c
}

// ---------------------------------------------------------------------------
//  Inti: evaluasi satu FIS.
//    x[]  : masukan (nIn buah).  y[] : keluaran (nOut buah).
//    xp[] : (opsional) masukan yang benar-benar dipakai setelah dipotong ke Range.
//  Mengembalikan false bila ada masukan NaN (sensor gagal) -> y = NaN, pemanggil memutuskan.
//  Masukan di luar Range dipotong (clamp) ke batas Range, sehingga selalu ada aturan yang aktif.
// ---------------------------------------------------------------------------
inline bool fisHitung(const FisSpec& f, const double* x, double* y, double* xp = nullptr) {
  double xv[FIS_MAX_IN];
  for (uint8_t i = 0; i < f.nIn; i++) {
    if (isnan(x[i])) { for (uint8_t k = 0; k < f.nOut; k++) y[k] = NAN; return false; }
    double v = x[i];
    if (v < f.lo[i]) v = f.lo[i];
    if (v > f.hi[i]) v = f.hi[i];
    xv[i] = v;
    if (xp) xp[i] = v;
  }
  double mu[FIS_MAX_IN][FIS_MAX_MF];
  for (uint8_t i = 0; i < f.nIn; i++)
    for (uint8_t m = 0; m < f.nMf[i]; m++) mu[i][m] = trapmf(xv[i], f.mf[i][m]);

  double num[FIS_MAX_OUT] = {0, 0}, den[FIS_MAX_OUT] = {0, 0};
  for (uint8_t r = 0; r < f.nRule; r++) {
    double w = 1.0;                                   // kekuatan penyulutan (DAN = perkalian)
    for (uint8_t i = 0; i < f.nIn; i++) {
      uint8_t idx = f.rIn[r][i];
      if (idx) w *= mu[i][idx - 1];
    }
    for (uint8_t k = 0; k < f.nOut; k++) {
      uint8_t o = f.rOut[r][k];
      if (o) { num[k] += w * f.konst[k][o - 1]; den[k] += w; }
    }
  }
  bool ok = true;
  for (uint8_t k = 0; k < f.nOut; k++) {
    if (den[k] > 0.0) y[k] = num[k] / den[k];
    else { y[k] = NAN; ok = false; }                  // tidak mungkin terjadi setelah clamp; dijaga saja
  }
  return ok;
}

// ---------------------------------------------------------------------------
//  Pembungkus per FIS
// ---------------------------------------------------------------------------
inline bool fisKipas(double suhuC, double rhPersen, double* z) {
  double x[2] = {suhuC, rhPersen};
  return fisHitung(FIS_KIPAS, x, z);
}
inline bool fisIrigasi(double suhuC, double soilPersen, double* z) {
  double x[2] = {suhuC, soilPersen};
  return fisHitung(FIS_IRIGASI, x, z);
}
// y[0] = perintah dosing (0..100), y[1] = perintah refill (0..100)
inline bool fisFertigasi(double tdsPpm, double ph, double levelPersen, double* y) {
  double x[3] = {tdsPpm, ph, levelPersen};
  return fisHitung(FIS_FERTIGASI, x, y);
}

// ---------------------------------------------------------------------------
//  Pengolah keluaran yang sudah ditetapkan
// ---------------------------------------------------------------------------
// Kipas: z = 0 -> mati; selain itu duty = maks(z, DUTY_KIPAS_MIN). Mengembalikan duty (%).
inline double dutyKipas(double z) {
  if (isnan(z) || z < 1e-9) return 0.0;
  return z > DUTY_KIPAS_MIN ? z : DUTY_KIPAS_MIN;
}
// Persamaan (2.16): D_n = D/100 * (2^n - 1), dibulatkan ke bilangan bulat.
inline int pwmDariDuty(double dutyPersen) {
  double maks = (double)((1 << PWM_BIT) - 1);
  double d = dutyPersen / 100.0 * maks;
  if (d < 0) d = 0;
  if (d > maks) d = maks;
  return (int)lround(d);
}
// Persamaan (3.8) untuk dua pompa irigasi; durasi < MIN_POMPA_S dianggap 0 (pompa tidak dinyalakan).
inline double durasiP2(double z) {
  if (isnan(z)) return 0.0;
  double t = K_IRIGASI_S_PER_Z * z;
  return t >= MIN_POMPA_S - 1e-9 ? t : 0.0;
}
inline double durasiP1(double z) {
  if (isnan(z)) return 0.0;
  double t = K_IRIGASI_S_PER_Z * z * RASIO_P1_P2;
  return t >= MIN_POMPA_S - 1e-9 ? t : 0.0;
}
