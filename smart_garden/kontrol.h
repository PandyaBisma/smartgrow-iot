// =============================================================================
//  kontrol.h  -  logika kendali: 3 FIS -> kipas, irigasi, refill, dosing; mode otomatis / manual
//
//  Aturan yang dipakai (keputusan rancangan; konstanta ada di konfigurasi.h dan fuzzy_sugeno.h):
//   1. Hanya SATU proses pompa pada satu waktu: irigasi > refill > dosing.
//   2. Irigasi: durasi P2 = 0,2 x z (s), P1 = 0,5 x durasi P2; durasi < 5 s diabaikan.
//      Pompa dipilih di awal tiap permintaan siram: P2 bila larutan layak, selain itu P1. Jeda JEDA_IRIGASI_MS.
//      P2 yang sedang menyiram DIHENTIKAN bila larutan menjadi tidak layak (pH, level, TDS, atau sensor tidak valid);
//      pemilihan P1/P2 diulang pada permintaan siram berikutnya.
//      Larutan layak = level >= 40 %, TDS 450-600 ppm, sensor valid, dan tandon siap; pH 5,5-6,5 hanya bila PH_KUNCI_P2 = 1.
//   3. Kipas: z = 0 mati; selain itu duty = maks(z, 40 %).
//   4. Refill (P3): mulai bila z refill >= 50, berhenti saat level >= 75 % atau batas waktu (lalu terkunci
//      sampai "Reset refill"). P3 dihentikan bila sensor level tidak valid.
//   5. Dosing (sesuai Scope Simulink): P5 (pulsa) -> P6 (pulsa) -> P4 aduk ADUK_MS -> tunggu PH_TUNGGU_MS -> FIS dinilai ulang.
//      Hanya mulai bila z dosing > 0, level >= 40 %, P3 tidak aktif, sensor pH/TDS dan level valid
//      (pH 5,5-6,5 hanya bila PH_KUNCI_DOSING = 1; alat tidak punya pengatur pH).
//      Bila salah satu syarat dilanggar di tengah siklus: siklus DITAHAN (pompa dosing OFF, posisi disimpan).
//      Setelah syarat terpenuhi lagi siklus DILANJUTKAN dari posisi terakhir (bagian yang sudah masuk tidak diulang).
//      Setelah N_DOSIS_MAKS siklus berturut-turut dan perintah dosing masih > 0 -> "dosing gagal".
//   6. pH untuk logika dibekukan selama siklus dosing (pulsa, aduk) dan PH_TUNGGU_MS sesudah mixer mati.
//   7. Gangguan komunikasi relai (aktuator.h): proses yang berjalan dihentikan di logika, tidak ada perintah ON baru.
// =============================================================================
#pragma once

enum Proses : uint8_t { PR_IDLE = 0, PR_IRIGASI = 1, PR_REFILL = 2, PR_DOSING = 3 };
enum DosingFase : uint8_t { DF_IDLE = 0, DF_P5, DF_P6, DF_ADUK, DF_TUNGGU };

struct Kontrol {
  uint8_t  mode;                       // 0 otomatis, 1 manual
  Proses   proses;
  // keluaran FIS
  double   zKipas, zIrigasi, zDosing, zRefill, duty;
  uint8_t  pwm;
  uint32_t tFis, tBoot; bool selesaiTick;
  // pH untuk logika
  double   phLogika; uint8_t phBeku; uint32_t phBekuSampai;   // phBeku: 0 bebas, 1 mixer ON, 2 menunggu
  // irigasi
  uint8_t  irPompa; uint32_t irMulai, irDurMs, irSelesaiT; bool irPernah;
  // refill
  uint32_t rfMulai, rfTmaxMs; bool rfGagal;
  // dosing
  DosingFase dFase; uint32_t dT0, dPulsaMs; uint8_t nPulsa; bool dosingGagal;
  bool     dTahan; uint32_t dElapsedMs; char dBlok[64];      // siklus ditahan: fase tersimpan di dFase, waktu yang sudah berjalan di dElapsedMs
  double   tdsSebelum, mlA, mlB, mlAsiklus, mlBsiklus, mlAparsial, mlBparsial;
  // manual / uji relai
  uint32_t aktivitasT;
  uint8_t  kipasManualPersen; uint32_t manualBatasMs[6];
  bool     ujiAktif; uint8_t ujiIdx; uint32_t ujiT0;
  Kontrol() { reset(); }
  void reset() {
    mode = 0; proses = PR_IDLE;
    zKipas = zIrigasi = zDosing = zRefill = NAN; duty = 0; pwm = 0; tFis = 0; tBoot = 0; selesaiTick = false;
    phLogika = NAN; phBeku = 0; phBekuSampai = 0;
    irPompa = 0; irMulai = irDurMs = irSelesaiT = 0; irPernah = false;
    rfMulai = rfTmaxMs = 0; rfGagal = false;
    dFase = DF_IDLE; dT0 = dPulsaMs = 0; nPulsa = 0; dosingGagal = false;
    dTahan = false; dElapsedMs = 0; dBlok[0] = 0;
    tdsSebelum = NAN; mlA = mlB = mlAsiklus = mlBsiklus = mlAparsial = mlBparsial = 0;
    kipasManualPersen = 0; for (uint8_t k = 0; k < 6; k++) manualBatasMs[k] = MANUAL_MAKS_ON_MS; ujiAktif = false; ujiIdx = 0; ujiT0 = 0;
  }
};
static Kontrol g_k;

// ---------------------------------------------------------------- bantu
static double volumeTandon2(double hCm) {                          // kerucut terpancung, mL (= cm^3)
  double rh = TANDON_R_BAWAH_CM + (TANDON_R_ATAS_CM - TANDON_R_BAWAH_CM) * hCm / TANDON_TINGGI_DALAM_CM;
  return 3.14159265358979 * hCm / 3.0 * (TANDON_R_BAWAH_CM * TANDON_R_BAWAH_CM + TANDON_R_BAWAH_CM * rh + rh * rh);
}

// Alasan larutan TIDAK layak (nullptr bila layak). Sensor tidak valid lebih dulu: nilainya tidak boleh dipercaya.
static const char* larutanTidakLayak() {
  static char b[96];
  const Sensor& s = g_sensor;
  if (!sensorAdsValid())   { snprintf(b, sizeof(b), "sensor pH/TDS (ADS1115) tidak valid"); return b; }
  if (!sensorLevelValid()) { snprintf(b, sizeof(b), "sensor level (HC-SR04) tidak valid"); return b; }
  if (isnan(g_k.phLogika)) { snprintf(b, sizeof(b), "pH belum tersedia"); return b; }
  if (s.tds < TDS_LAYAK_MIN || s.tds > TDS_LAYAK_MAX) { snprintf(b, sizeof(b), "TDS %.0f ppm di luar 450-600", s.tds); return b; }
  if (PH_KUNCI_P2 && (g_k.phLogika < PH_LAYAK_MIN || g_k.phLogika > PH_LAYAK_MAX)) { snprintf(b, sizeof(b), "pH %.2f di luar 5,5-6,5", g_k.phLogika); return b; }
  if (s.level < LEVEL_LAYAK_MIN_PCT) { snprintf(b, sizeof(b), "level %.1f %% < 40 %%", s.level); return b; }
  return nullptr;
}
static bool larutanLayak() { return larutanTidakLayak() == nullptr; }
// Tandon_Siap: larutan layak dan tidak ada proses tandon 2 yang berjalan / pH masih dibekukan.
static bool tandonSiap() {
  return larutanLayak() && g_k.phBeku == 0 && g_k.proses != PR_REFILL && g_k.proses != PR_DOSING;
}

static void kontrolBatalUji(uint32_t now) {
  if (!g_k.ujiAktif) return;
  g_k.ujiAktif = false;
  aktSemuaOff(now, "uji relai dibatalkan");
}

// ---------------------------------------------------------------- mode
static void kontrolSetMode(uint8_t mode, uint32_t now) {
  if (mode == g_k.mode) return;
  aktSemuaOff(now, "ganti mode");
  aktKipas(0);
  g_k.ujiAktif = false;
  g_k.proses = PR_IDLE; g_k.dFase = DF_IDLE; g_k.irPompa = 0; g_k.dTahan = false; g_k.mlAparsial = g_k.mlBparsial = 0;
  g_k.kipasManualPersen = 0;
  g_k.irPernah = false;                         // masuk otomatis: tidak menunggu jeda lama
  g_k.mode = mode; g_k.aktivitasT = now;
  logEvt("MODE;%s", mode == 0 ? "OTOMATIS" : "MANUAL");
}

static void kontrolResetRefill() { g_k.rfGagal = false; logEvt("RESET;REFILL"); }
static void kontrolResetDosing() {
  g_k.nPulsa = 0; g_k.dosingGagal = false;
  if (g_k.dTahan) { g_k.dTahan = false; g_k.dFase = DF_IDLE; g_k.mlAparsial = g_k.mlBparsial = 0; logEvt("DOSIS;BATAL;siklus yang ditahan dibatalkan lewat reset"); }
  logEvt("RESET;DOSING");
}

// ---------------------------------------------------------------- manual
static bool kontrolManualPompa(uint8_t k, bool on, uint32_t now) {
  if (g_k.mode != 1 || g_k.ujiAktif) return false;
  g_k.aktivitasT = now;
  if (on && k >= 1 && k <= 6) g_k.manualBatasMs[k - 1] = MANUAL_MAKS_ON_MS;
  return aktSet(k, on, now, "manual");
}
// Pulsa pompa dengan lebar tertentu (ms) lewat timer firmware, untuk mengukur volume per pulsa. Hanya mode manual.
static bool kontrolManualPulsa(uint8_t k, uint32_t ms, uint32_t now) {
  if (g_k.mode != 1 || g_k.ujiAktif || k < 1 || k > 6 || ms < 100 || ms > MANUAL_MAKS_ON_MS) return false;
  g_k.aktivitasT = now;
  if (!aktSet(k, true, now, "pulsa manual")) return false;
  g_k.manualBatasMs[k - 1] = ms;
  return true;
}
static void kontrolManualKipas(uint8_t persen, uint32_t now) {
  if (g_k.mode != 1) return;
  g_k.aktivitasT = now;
  if (persen > 100) persen = 100;
  g_k.kipasManualPersen = persen;
  g_k.duty = persen;
  g_k.pwm = (uint8_t)pwmDariDuty(persen);
  aktKipas(g_k.pwm);
  logEvt("KIPAS;manual;%u%%;pwm=%u", persen, g_k.pwm);
}
static void kontrolMulaiUji(uint32_t now) {
  if (g_k.mode != 1) return;
  g_k.aktivitasT = now;
  aktSemuaOff(now, "awal uji relai");
  g_k.ujiAktif = true; g_k.ujiIdx = 1; g_k.ujiT0 = now;
  aktSet(1, true, now, "uji relai");
}

// ---------------------------------------------------------------- bagian-bagian siklus kendali
static void kontrolFis(uint32_t now) {
  const Sensor& s = g_sensor;
  if (!lewat(now, g_k.tFis, PERIODE_FIS_MS)) return;
  g_k.tFis = now;
  double z;
  g_k.zKipas = (s.udaraOk() && fisKipas(s.suhuRata, s.rhRata, &z)) ? z : NAN;
  g_k.zIrigasi = (s.udaraOk() && s.tanahOk() && fisIrigasi(s.suhuRata, s.soilRata, &z)) ? z : NAN;
  double y[2];
  if (s.adsOk && s.levelOk && !isnan(g_k.phLogika) && fisFertigasi(s.tds, g_k.phLogika, s.level, y)) {
    g_k.zDosing = sensorAdsValid() && sensorLevelValid() ? y[0] : NAN;   // dosing butuh pH, TDS, dan level yang valid
    g_k.zRefill = sensorLevelValid() ? y[1] : NAN;                       // refill hanya butuh level yang valid (P3 berhenti bila level tidak valid)
  } else { g_k.zDosing = NAN; g_k.zRefill = NAN; }
}

static void kontrolPhBeku(uint32_t now) {
  // beku sejak pulsa pertama dosing (juga selama siklus ditahan) dan selama mixer menyala; PH_TUNGGU_MS sesudah mixer mati
  bool dosingBeku = g_k.dFase == DF_P5 || g_k.dFase == DF_P6 || (g_k.dTahan && g_k.dFase != DF_IDLE);
  if (g_akt.aktif(4) || dosingBeku) { g_k.phBeku = 1; }
  else if (g_k.phBeku == 1) { g_k.phBeku = 2; g_k.phBekuSampai = now + PH_TUNGGU_MS; }
  if (g_k.phBeku == 2 && !belumSampai(now, g_k.phBekuSampai)) g_k.phBeku = 0;
  if (g_k.phBeku == 0 && g_sensor.adsOk) g_k.phLogika = g_sensor.ph;
}

static void kontrolKipasOtomatis() {
  g_k.duty = dutyKipas(g_k.zKipas);
  uint8_t p = (uint8_t)pwmDariDuty(g_k.duty);
  if (p != g_k.pwm) {
    bool geser = (p == 0) != (g_k.pwm == 0);
    g_k.pwm = p;
    aktKipas(p);
    if (geser) logEvt("KIPAS;%s;duty=%.1f;pwm=%u", p ? "ON" : "OFF", g_k.duty, p);
  }
}

static void irigasiSelesai(uint32_t now, const char* alasan) {
  aktSet(g_k.irPompa, false, now, alasan);
  g_k.irPompa = 0; g_k.irSelesaiT = now; g_k.irPernah = true; g_k.proses = PR_IDLE; g_k.selesaiTick = true;
}

static void kontrolIrigasi(uint32_t now) {
  if (g_k.proses == PR_IRIGASI) {
    if (g_k.irPompa == 2) {
      const char* a = larutanTidakLayak();
      if (a) { char t[120]; snprintf(t, sizeof(t), "larutan tidak layak, irigasi dihentikan (%s)", a); irigasiSelesai(now, t); return; }
    }
    if (lewat(now, g_k.irMulai, g_k.irDurMs)) irigasiSelesai(now, "durasi irigasi selesai");
    return;
  }
  if (g_k.proses != PR_IDLE || isnan(g_k.zIrigasi)) return;
  if (g_k.irPernah && !lewat(now, g_k.irSelesaiT, JEDA_IRIGASI_MS)) return;
  bool p2 = tandonSiap();
  double t = p2 ? durasiP2(g_k.zIrigasi) : durasiP1(g_k.zIrigasi);
  if (t <= 0.0) return;
  g_k.irPompa = p2 ? 2 : 1;
  g_k.irDurMs = (uint32_t)(t * 1000.0 + 0.5);
  g_k.irMulai = now;
  if (aktSet(g_k.irPompa, true, now, p2 ? "irigasi larutan" : "irigasi air")) {
    g_k.proses = PR_IRIGASI;
    const char* why = p2 ? "larutan layak" : (larutanTidakLayak() ? larutanTidakLayak() : "tandon belum siap (pH masih dibekukan)");
    logEvt("IRIGASI;mulai;P%u;z=%.2f;t=%.2f s;dipilih karena %s", g_k.irPompa, g_k.zIrigasi, t, why);
  } else g_k.irPompa = 0;
}

static void kontrolRefill(uint32_t now) {
  const Sensor& s = g_sensor;
  if (g_k.proses == PR_REFILL) {
    if (!sensorLevelValid()) {                                  // tanpa level yang valid, kapan berhenti tidak diketahui
      aktSet(3, false, now, "refill dihentikan: sensor level tidak valid"); g_k.proses = PR_IDLE; g_k.selesaiTick = true;
      logEvt("REFILL;DIHENTIKAN;sensor level (HC-SR04) tidak valid;level terakhir=%.1f;t=%lu ms", s.level, (unsigned long)(now - g_k.rfMulai));
      return;
    }
    if (s.levelOk && s.level >= REFILL_TARGET_PCT) {
      aktSet(3, false, now, "refill selesai"); g_k.proses = PR_IDLE; g_k.selesaiTick = true;
      logEvt("REFILL;selesai;level=%.1f;t=%lu ms", s.level, (unsigned long)(now - g_k.rfMulai));
    } else if (lewat(now, g_k.rfMulai, g_k.rfTmaxMs)) {
      aktSet(3, false, now, "refill batas waktu"); g_k.proses = PR_IDLE; g_k.rfGagal = true; g_k.selesaiTick = true;
      logEvt("REFILL;GAGAL;batas waktu;level=%.1f;terkunci sampai reset", s.level);
    }
    return;
  }
  if (g_k.proses != PR_IDLE || g_k.selesaiTick || g_k.rfGagal || isnan(g_k.zRefill) || !sensorLevelValid()) return;
  if (g_k.zRefill < REFILL_ON_Z || s.level >= REFILL_TARGET_PCT) return;
  double hNow = s.level / 100.0 * TINGGI_OPERASI_CM;
  double hTgt = REFILL_TARGET_PCT / 100.0 * TINGGI_OPERASI_CM;
  double tPerkiraan = (volumeTandon2(hTgt) - volumeTandon2(hNow)) / DEBIT_P3_MIN_ML_S;
  g_k.rfTmaxMs = (uint32_t)(REFILL_TMAX_FAKTOR * tPerkiraan * 1000.0);
  g_k.rfMulai = now;
  if (aktSet(3, true, now, "refill")) {
    g_k.proses = PR_REFILL;
    logEvt("REFILL;mulai;z=%.2f;level=%.1f;tmax=%.0f s", g_k.zRefill, s.level, g_k.rfTmaxMs / 1000.0);
  }
}


// ---------------------------------------------------------------- dosing
// Syarat dosing: level >= 40 %, P3 tidak aktif; pH 5,5-6,5 (pH logika) hanya bila PH_KUNCI_DOSING = 1;
// ditambah: sensor pH/TDS dan level valid, komunikasi relai normal. nullptr = tidak ada pelanggaran.
static const char* dosingPelanggaran() {
  static char b[96];
  const Sensor& s = g_sensor;
  if (!g_akt.relaiOk)      { snprintf(b, sizeof(b), "gangguan komunikasi relai"); return b; }
  if (!sensorAdsValid())   { snprintf(b, sizeof(b), "sensor pH/TDS (ADS1115) tidak valid"); return b; }
  if (!sensorLevelValid()) { snprintf(b, sizeof(b), "sensor level (HC-SR04) tidak valid"); return b; }
  if (isnan(g_k.phLogika)) { snprintf(b, sizeof(b), "pH belum tersedia"); return b; }
  if (PH_KUNCI_DOSING && (g_k.phLogika < PH_LAYAK_MIN || g_k.phLogika > PH_LAYAK_MAX)) { snprintf(b, sizeof(b), "pH %.2f di luar 5,5-6,5", g_k.phLogika); return b; }
  if (s.level < LEVEL_LAYAK_MIN_PCT) { snprintf(b, sizeof(b), "level %.1f %% < 40 %%", s.level); return b; }
  if (g_akt.aktif(3))      { snprintf(b, sizeof(b), "P3 (refill) aktif"); return b; }
  return nullptr;
}

static const char* dosingFaseNama(DosingFase f) {
  return f == DF_P5 ? "P5 (nutrisi A)" : f == DF_P6 ? "P6 (nutrisi B)" : f == DF_ADUK ? "pengadukan P4" : f == DF_TUNGGU ? "tunggu stabil" : "-";
}
static uint32_t dosingDurasiFase(DosingFase f) {
  return (f == DF_P5 || f == DF_P6) ? g_k.dPulsaMs : (f == DF_ADUK ? ADUK_MS : PH_TUNGGU_MS);
}

// Hentikan siklus yang berjalan dan simpan posisinya. Bagian yang sudah masuk TIDAK diulang saat dilanjutkan.
static void dosingTahan(uint32_t now, const char* alasan) {
  uint32_t dur = dosingDurasiFase(g_k.dFase);
  uint32_t el = (uint32_t)(now - g_k.dT0); if (el > dur) el = dur;
  const char* aMasuk = g_k.dFase == DF_P5 ? (el > 0 ? "sebagian" : "belum") : "penuh";
  const char* bMasuk = g_k.dFase == DF_P5 ? "belum" : (g_k.dFase == DF_P6 ? (el > 0 ? "sebagian" : "belum") : "penuh");
  if (g_k.dFase == DF_P5) { aktSet(5, false, now, "dosing ditahan"); double m = P5_A * (el / 1000.0); g_k.mlA += m; g_k.mlAparsial += m; }
  else if (g_k.dFase == DF_P6) { aktSet(6, false, now, "dosing ditahan"); double m = P6_A * (el / 1000.0); g_k.mlB += m; g_k.mlBparsial += m; }
  else if (g_k.dFase == DF_ADUK) aktSet(4, false, now, "dosing ditahan");
  g_k.dElapsedMs = el; g_k.dTahan = true; g_k.proses = PR_IDLE; g_k.selesaiTick = true;
  logEvt("DOSIS;TAHAN;siklus=%u;fase=%s;A_masuk=%s;B_masuk=%s;alasan=%s;sisa fase=%lu ms", g_k.nPulsa, dosingFaseNama(g_k.dFase), aMasuk, bMasuk, alasan, (unsigned long)(dur - el));
}

// Lanjutkan siklus yang ditahan dari posisi terakhir (hanya dipanggil saat proses lain tidak berjalan).
static void dosingLanjut(uint32_t now) {
  if (!isnan(g_k.zDosing) && g_k.zDosing <= 0.0) {             // TDS sudah tercapai selama ditahan: siklus tidak diselesaikan
    g_k.dTahan = false; g_k.dFase = DF_IDLE; g_k.mlAparsial = g_k.mlBparsial = 0; g_k.dBlok[0] = 0;
    logEvt("DOSIS;BATAL;perintah dosing sudah 0 saat siklus ditahan");
    return;
  }
  if (dosingPelanggaran()) return;                              // belum boleh
  bool ok = true;
  if (g_k.dFase == DF_P5) ok = aktSet(5, true, now, "dosing A dilanjutkan");
  else if (g_k.dFase == DF_P6) ok = aktSet(6, true, now, "dosing B dilanjutkan");
  else if (g_k.dFase == DF_ADUK) ok = aktSet(4, true, now, "pengadukan dilanjutkan");
  if (!ok) return;
  g_k.dT0 = now - g_k.dElapsedMs; g_k.dTahan = false; g_k.proses = PR_DOSING; g_k.dBlok[0] = 0;
  logEvt("DOSIS;LANJUT;siklus=%u;fase=%s;sisa fase=%lu ms", g_k.nPulsa, dosingFaseNama(g_k.dFase), (unsigned long)(dosingDurasiFase(g_k.dFase) - g_k.dElapsedMs));
}

static void kontrolDosing(uint32_t now) {
  const Sensor& s = g_sensor;
  if (g_k.proses == PR_DOSING) {
    const char* v = dosingPelanggaran();
    if (v) { dosingTahan(now, v); return; }
    switch (g_k.dFase) {
      case DF_P5:
        if (lewat(now, g_k.dT0, g_k.dPulsaMs)) {
          aktSet(5, false, now, "pulsa A selesai");
          g_k.mlA += g_k.mlAsiklus - g_k.mlAparsial; g_k.mlAparsial = 0;
          g_k.dFase = DF_P6; g_k.dT0 = now;
          if (aktSet(6, true, now, "dosing B")) { /* lanjut */ }
          else dosingTahan(now, g_akt.relaiOk ? "P6 tidak dapat dinyalakan" : "gangguan komunikasi relai");
        }
        break;
      case DF_P6:
        if (lewat(now, g_k.dT0, g_k.dPulsaMs)) {
          aktSet(6, false, now, "pulsa B selesai");
          g_k.mlB += g_k.mlBsiklus - g_k.mlBparsial; g_k.mlBparsial = 0;
          g_k.dFase = DF_ADUK; g_k.dT0 = now;
          if (aktSet(4, true, now, "pengadukan")) { /* lanjut */ }
          else dosingTahan(now, g_akt.relaiOk ? "P4 tidak dapat dinyalakan" : "gangguan komunikasi relai");
        }
        break;
      case DF_ADUK:
        if (lewat(now, g_k.dT0, ADUK_MS)) { aktSet(4, false, now, "pengadukan selesai"); g_k.dFase = DF_TUNGGU; g_k.dT0 = now; }
        break;
      case DF_TUNGGU:
        if (lewat(now, g_k.dT0, PH_TUNGGU_MS)) {
          logEvt("DOSIS;siklus=%u;tA=tB=%.2f s;mlA=%.2f;mlB=%.2f;TDS_awal=%.1f;TDS_akhir=%.1f;dTDS=%.1f",
                 g_k.nPulsa, g_k.dPulsaMs / 1000.0, g_k.mlAsiklus, g_k.mlBsiklus, g_k.tdsSebelum, s.tds, s.tds - g_k.tdsSebelum);
          g_k.proses = PR_IDLE; g_k.dFase = DF_IDLE; g_k.selesaiTick = true;
        }
        break;
      default: break;
    }
    return;
  }
  if (g_k.proses != PR_IDLE) return;
  if (g_k.dTahan) { if (!g_k.selesaiTick) dosingLanjut(now); return; }
  if (isnan(g_k.zDosing)) { g_k.dBlok[0] = 0; return; }
  if (g_k.zDosing <= 0.0) {                                   // perintah kembali 0: kondisi sudah baik
    g_k.dBlok[0] = 0;
    if (g_k.nPulsa || g_k.dosingGagal) { g_k.nPulsa = 0; g_k.dosingGagal = false; logEvt("DOSIS;selesai;perintah kembali 0"); }
    return;
  }
  if (g_k.selesaiTick || g_k.dosingGagal || g_k.phBeku != 0) return;
  if (g_k.nPulsa >= N_DOSIS_MAKS) {
    g_k.dosingGagal = true;
    logEvt("DOSIS;GAGAL;%u siklus tanpa perintah dosing turun ke 0;z=%.2f;TDS=%.1f", g_k.nPulsa, g_k.zDosing, s.tds);
    return;
  }
  const char* v = dosingPelanggaran();
  if (v) {                                                    // dosing diminta FIS tetapi syarat belum terpenuhi: catat sekali per alasan
    if (strncmp(g_k.dBlok, v, sizeof(g_k.dBlok) - 1) != 0) { strncpy(g_k.dBlok, v, sizeof(g_k.dBlok) - 1); g_k.dBlok[sizeof(g_k.dBlok) - 1] = 0; logEvt("DOSIS;TIDAK_MULAI;z=%.2f;alasan=%s", g_k.zDosing, v); }
    return;
  }
  g_k.dBlok[0] = 0;
  double t = KD_DOSING_S_PER_Z * g_k.zDosing;
  if (t > T_DOSIS_MAKS_S) t = T_DOSIS_MAKS_S;
  if (t < T_DOSIS_MIN_S) return;
  g_k.dPulsaMs = (uint32_t)(t * 1000.0 + 0.5);
  g_k.tdsSebelum = s.tds;
  g_k.mlAsiklus = P5_A * t + P5_B; g_k.mlBsiklus = P6_A * t + P6_B;
  g_k.mlAparsial = g_k.mlBparsial = 0;
  if (!aktSet(5, true, now, "dosing A")) return;
  g_k.proses = PR_DOSING; g_k.dFase = DF_P5; g_k.dT0 = now; g_k.nPulsa++;
  logEvt("DOSIS;mulai;siklus=%u;z=%.2f;t=%.2f s;urutan P5>P6>P4", g_k.nPulsa, g_k.zDosing, t);
}

static void kontrolManualDanUji(uint32_t now) {
  if (g_k.ujiAktif) {
    if (lewat(now, g_k.ujiT0, UJI_RELAI_MS)) {
      aktSet(g_k.ujiIdx, false, now, "uji relai");
      if (g_k.ujiIdx >= 6) { g_k.ujiAktif = false; logEvt("UJI;relai selesai"); }
      else { g_k.ujiIdx++; g_k.ujiT0 = now; aktSet(g_k.ujiIdx, true, now, "uji relai"); }
    }
    return;
  }
  for (uint8_t k = 1; k <= 6; k++)                            // pompa manual mati otomatis
    if (g_akt.aktif(k) && lewat(now, g_akt.onSejak[k - 1], g_k.manualBatasMs[k - 1])) aktSet(k, false, now, g_k.manualBatasMs[k - 1] < MANUAL_MAKS_ON_MS ? "pulsa manual selesai" : "manual: batas waktu ON");
}

// Jeda pembacaan sensor selama pulsa dosing (lebar pulsa pendek, loop tidak boleh tertahan sensor)
static bool kontrolTundaSensor() {
  if (g_k.mode == 1) {                                         // pulsa manual: jangan biarkan pembacaan sensor menggeser lebar pulsa
    for (uint8_t k = 1; k <= 6; k++) if (g_akt.aktif(k) && g_k.manualBatasMs[k - 1] < MANUAL_MAKS_ON_MS) return true;
    return false;
  }
  return g_k.proses == PR_DOSING && (g_k.dFase == DF_P5 || g_k.dFase == DF_P6);
}

// Komunikasi relai terganggu: proses yang berjalan dihentikan di logika (pompa dicoba dimatikan oleh aktSinkron()).
static void kontrolRelaiGangguan(uint32_t now) {
  if (g_k.proses == PR_IRIGASI) {
    g_k.irPompa = 0; g_k.irSelesaiT = now; g_k.irPernah = true; g_k.proses = PR_IDLE;
    logEvt("IRIGASI;DIHENTIKAN;gangguan komunikasi relai (status relai tidak diketahui)");
  } else if (g_k.proses == PR_REFILL) {
    g_k.proses = PR_IDLE;
    logEvt("REFILL;DIHENTIKAN;gangguan komunikasi relai (status relai tidak diketahui);level=%.1f", g_sensor.level);
  } else if (g_k.proses == PR_DOSING) dosingTahan(now, "gangguan komunikasi relai");
}

static void kontrolUpdate(uint32_t now) {
  g_k.selesaiTick = false;
  kontrolPhBeku(now);
  kontrolFis(now);
  if (g_k.mode == 0) {
    if (!lewat(now, g_k.tBoot, WARMUP_AWAL_MS)) return;       // pemanasan filter: belum ada keputusan
    kontrolKipasOtomatis();
    if (!g_akt.relaiOk) { kontrolRelaiGangguan(now); return; }   // tidak ada proses baru selama relai tidak dapat dipercaya
    kontrolIrigasi(now);
    kontrolRefill(now);
    kontrolDosing(now);
  } else {
    if (MANUAL_BALIK_OTO_MS > 0 && !g_k.ujiAktif && lewat(now, g_k.aktivitasT, MANUAL_BALIK_OTO_MS)) {
      logEvt("MODE;manual tanpa aktivitas %lu s, kembali ke otomatis", (unsigned long)(MANUAL_BALIK_OTO_MS / 1000));
      kontrolSetMode(0, now); return;
    }
    kontrolManualDanUji(now);
  }
}
