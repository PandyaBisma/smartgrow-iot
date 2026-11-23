// =============================================================================
//  sensor.h  -  pembacaan, penyaringan, dan konversi sensor (non-blocking, berbasis millis)
//
//  DHT22 2,5 s | tanah 0,5 s | HC-SR04 0,5 s | TDS+pH (ADS1115) 0,3 s  (BAB III Subbab 3.4)
//  Data tidak valid -> memakai nilai valid terakhir; hasil dibatasi pada rentang wajar.
// =============================================================================
#pragma once

static inline bool lewat(uint32_t now, uint32_t t0, uint32_t durMs) { return (uint32_t)(now - t0) >= durMs; }
static inline bool belumSampai(uint32_t now, uint32_t batas) { return (int32_t)(batas - now) > 0; }

// Interpolasi linear sepotong-sepotong (persamaan 2.1). xs menaik. Di luar rentang: garis segmen ujung.
static double interpPotongan(double x, const double* xs, const double* ys, uint8_t n) {
  uint8_t i = 1;
  while (i < n - 1 && x > xs[i]) i++;
  return ys[i - 1] + (x - xs[i - 1]) * (ys[i] - ys[i - 1]) / (xs[i] - xs[i - 1]);
}
static inline double batas(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

struct RataBergerak {                       // moving average N_MA (persamaan 3.1)
  int32_t b[N_MA]; uint8_t n; uint8_t i; int64_t jum;
  RataBergerak() : n(0), i(0), jum(0) { for (uint8_t k = 0; k < N_MA; k++) b[k] = 0; }
  void tambah(int32_t v) {
    if (n < N_MA) { b[i] = v; jum += v; n++; }
    else          { jum += (int64_t)v - b[i]; b[i] = v; }
    i = (uint8_t)((i + 1) % N_MA);
  }
  double rata() const { return n ? (double)jum / n : NAN; }
};

struct Median7 {
  float b[N_MEDIAN]; uint8_t n; uint8_t i;
  Median7() : n(0), i(0) { for (uint8_t k = 0; k < N_MEDIAN; k++) b[k] = 0; }
  void kosong() { n = 0; i = 0; }
  void tambah(float v) { b[i] = v; i = (uint8_t)((i + 1) % N_MEDIAN); if (n < N_MEDIAN) n++; }
  bool penuh() const { return n == N_MEDIAN; }
  float median() const {
    float t[N_MEDIAN];
    for (uint8_t k = 0; k < n; k++) t[k] = b[k];
    for (uint8_t a = 1; a < n; a++) { float v = t[a]; int8_t c = (int8_t)a - 1; while (c >= 0 && t[c] > v) { t[c + 1] = t[c]; c--; } t[c + 1] = v; }
    return t[n / 2];
  }
};

// Status validitas bacaan (lihat FAKTOR_UMUR_* di konfigurasi.h)
enum StatusSensor : uint8_t { SS_BELUM = 0, SS_BARU = 1, SS_LAMA = 2, SS_GAGAL = 3 };
enum SensorId : uint8_t { SN_DHT1 = 0, SN_DHT2 = 1, SN_ADS = 2, SN_HC = 3, SN_N = 4 };
static const char* const NAMA_SENSOR[SN_N] = {"DHT1", "DHT2", "ADS1115", "HC-SR04"};
static const char* const GUNA_SENSOR[SN_N] = {"suhu dan RH", "suhu dan RH", "pH dan TDS", "level"};

struct Sensor {
  // udara
  float suhu[2], rh[2]; bool dhtOk[2]; uint8_t dhtGagal[2];
  float suhuRata, rhRata;
  // tanah
  RataBergerak soilRaw[3]; float soil[3]; float soilRata;
  // larutan (ADS1115)
  RataBergerak adsRaw[2]; double tegTds, tegPh; float tds, ph; bool adsOk; uint8_t adsGagal;
  // level
  Median7 jarak; float jarakCm, level; bool levelOk; uint8_t hcGagal; uint32_t levelTundaSampai; bool levelTunda;
  // pewaktu
  uint32_t tDht, tSoil, tHc, tAds;
  // validitas bacaan: kapan tiap sensor TERAKHIR memberi nilai valid, dan statusnya
  uint32_t tValid[SN_N], jedaSaatValid[SN_N]; bool pernah[SN_N]; uint8_t status[SN_N], statusLog[SN_N];
  uint32_t jedaTotal, tJedaMulai; bool dalamJeda;       // jeda pembacaan yang disengaja (pulsa dosing) tidak dihitung sebagai kegagalan

  Sensor() {
    for (uint8_t i = 0; i < SN_N; i++) { tValid[i] = 0; jedaSaatValid[i] = 0; pernah[i] = false; status[i] = SS_BELUM; statusLog[i] = SS_BELUM; }
    jedaTotal = 0; tJedaMulai = 0; dalamJeda = false;
    for (uint8_t k = 0; k < 2; k++) { suhu[k] = NAN; rh[k] = NAN; dhtOk[k] = false; dhtGagal[k] = 0; }
    suhuRata = NAN; rhRata = NAN;
    for (uint8_t k = 0; k < 3; k++) soil[k] = NAN;
    soilRata = NAN; tegTds = NAN; tegPh = NAN; tds = NAN; ph = NAN; adsOk = false; adsGagal = 0;
    jarakCm = NAN; level = NAN; levelOk = false; hcGagal = 0; levelTundaSampai = 0; levelTunda = false;
    tDht = tSoil = tHc = tAds = 0;
  }
  bool udaraOk() const { return !isnan(suhuRata) && !isnan(rhRata); }
  bool tanahOk() const { return !isnan(soilRata); }
};
static Sensor g_sensor;

// Setelah pompa yang memengaruhi tandon 2 mati, permukaan bergolak: abaikan HC-SR04 sebentar.
static void sensorTundaLevel(uint32_t now) {
  g_sensor.levelTundaSampai = now + TUNDA_LEVEL_MS;
  g_sensor.levelTunda = true;
  g_sensor.jarak.kosong();
}

static void sensorCatatValid(Sensor& s, uint8_t id, uint32_t now) {
  s.tValid[id] = now; s.jedaSaatValid[id] = s.jedaTotal; s.pernah[id] = true;
}
static uint32_t sensorPeriode(uint8_t id) { return id <= SN_DHT2 ? PERIODE_DHT_MS : (id == SN_ADS ? PERIODE_ADS_MS : PERIODE_HC_MS); }
static uint32_t sensorUmur(const Sensor& s, uint8_t id, uint32_t now) {
  uint32_t u = (uint32_t)(now - s.tValid[id]);
  uint32_t jeda = (uint32_t)(s.jedaTotal - s.jedaSaatValid[id]) + (s.dalamJeda ? (uint32_t)(now - s.tJedaMulai) : 0u);
  return u > jeda ? u - jeda : 0u;
}
static bool sensorValid(uint8_t id) { return g_sensor.status[id] == SS_BARU || g_sensor.status[id] == SS_LAMA; }
static bool sensorAdsValid()   { return sensorValid(SN_ADS) && g_sensor.adsOk; }       // pH dan TDS
static bool sensorLevelValid() { return sensorValid(SN_HC) && g_sensor.levelOk; }

static double levelDariJarak(double d) {
  return batas((D_KOSONG_CM - d) / TINGGI_OPERASI_CM * 100.0, 0.0, 100.0);
}

static void bacaDht(Sensor& s, uint32_t now) {
  float t[2], h[2];
  for (uint8_t k = 0; k < 2; k++) {
    bool ok = halBacaDHT(k, t[k], h[k]) && t[k] > -40 && t[k] < 80 && h[k] >= 0 && h[k] <= 100;
    if (ok) { s.suhu[k] = t[k]; s.rh[k] = h[k]; s.dhtOk[k] = true; s.dhtGagal[k] = 0; sensorCatatValid(s, (uint8_t)(SN_DHT1 + k), now); }
    else if (s.dhtGagal[k] < 255) s.dhtGagal[k]++;
  }
  double st = 0, sr = 0; uint8_t n = 0;                        // hanya sensor yang pembacaan terakhirnya valid
  for (uint8_t k = 0; k < 2; k++) if (s.dhtOk[k] && s.dhtGagal[k] == 0) { st += s.suhu[k]; sr += s.rh[k]; n++; }
  if (n) { s.suhuRata = (float)(st / n); s.rhRata = (float)(sr / n); }   // keduanya gagal: rata-rata terakhir dipertahankan
}

static void bacaTanah(Sensor& s) {
  double jum = 0;
  for (uint8_t k = 0; k < 3; k++) {
    s.soilRaw[k].tambah((int32_t)halBacaSoilRaw(k));
    s.soil[k] = (float)batas(interpPotongan(s.soilRaw[k].rata(), SOIL_ADC[k], SOIL_PCT, 5), 0.0, 100.0);
    jum += s.soil[k];
  }
  if (s.soilRaw[0].n >= N_MA && s.soilRaw[1].n >= N_MA && s.soilRaw[2].n >= N_MA) s.soilRata = (float)(jum / 3.0);   // siap setelah filter penuh
}

static void bacaAds(Sensor& s, uint32_t now) {
  int16_t r0, r1;
  if (!(halBacaADS(0, r0) && halBacaADS(1, r1))) { if (s.adsGagal < 255) s.adsGagal++; return; }
  s.adsGagal = 0; sensorCatatValid(s, SN_ADS, now);
  s.adsRaw[0].tambah(r0); s.adsRaw[1].tambah(r1);
  s.tegTds = s.adsRaw[0].rata() * ADS_VOLT_PER_COUNT;
  s.tegPh  = s.adsRaw[1].rata() * ADS_VOLT_PER_COUNT;
  double tds = interpPotongan(s.tegTds, TDS_V, TDS_PPM, 5);
  tds = tds / (1.0 + KOEF_SUHU_TDS * (SUHU_LARUTAN_C - SUHU_ACUAN_TDS_C));     // persamaan (2.6)
  s.tds = (float)(tds < 0.0 ? 0.0 : tds);
  s.ph  = (float)batas(PH_A * s.tegPh + PH_B, 0.0, 14.0);                      // persamaan (3.4)
  if (s.adsRaw[0].n >= N_MA && s.adsRaw[1].n >= N_MA) s.adsOk = true;      // siap setelah filter penuh
}

static void bacaHc(Sensor& s, uint32_t now) {
  float d;
  bool ok = halBacaJarakCm(d) && d >= JARAK_MIN_CM && d <= JARAK_MAX_CM;
  if (!ok) { if (s.hcGagal < 255) s.hcGagal++; return; }          // level tetap nilai valid terakhir
  s.hcGagal = 0; sensorCatatValid(s, SN_HC, now);          // sensor menjawab (walau sampel dibuang selama masa tunda)
  if (s.levelTunda) {
    if (belumSampai(now, s.levelTundaSampai)) return;             // masih dalam masa tunda
    s.levelTunda = false;
  }
  s.jarak.tambah(d);
  if (s.jarak.penuh()) {
    s.jarakCm = s.jarak.median();
    s.level = (float)levelDariJarak(s.jarakCm);
    s.levelOk = true;
  }
}

// Hitung status tiap sensor dari umur bacaan valid terakhir; catat perubahan di Serial (nama sensor + akibatnya).
static void sensorEvaluasi(uint32_t now) {
  Sensor& s = g_sensor;
  for (uint8_t id = 0; id < SN_N; id++) {
    uint8_t st;
    if (!s.pernah[id]) st = SS_BELUM;
    else {
      double T = (double)sensorPeriode(id); uint32_t u = sensorUmur(s, id, now);
      st = u <= FAKTOR_UMUR_BARU * T ? SS_BARU : (u <= FAKTOR_UMUR_BATAS * T ? SS_LAMA : SS_GAGAL);
    }
    s.status[id] = st;
    if (st == s.statusLog[id]) continue;
    uint8_t lama = s.statusLog[id]; s.statusLog[id] = st;
    if (st == SS_GAGAL)      logEvt("SENSOR;%s;GAGAL;%s tidak valid, tidak dipakai untuk keputusan;terakhir valid %lu ms lalu", NAMA_SENSOR[id], GUNA_SENSOR[id], (unsigned long)sensorUmur(s, id, now));
    else if (st == SS_LAMA)  logEvt("SENSOR;%s;LAMA;satu pembacaan terlewat (ditoleransi);umur=%lu ms", NAMA_SENSOR[id], (unsigned long)sensorUmur(s, id, now));
    else if (st == SS_BARU && lama == SS_GAGAL) logEvt("SENSOR;%s;PULIH;pembacaan valid kembali", NAMA_SENSOR[id]);
  }
}

// tunda = true selama pulsa dosing berjalan: pembacaan ditunda agar lebar pulsa tidak meleset
// (jeda yang disengaja ini tidak dihitung sebagai umur bacaan)
static void sensorUpdate(uint32_t now, bool tunda) {
  Sensor& s = g_sensor;
  if (tunda) { if (!s.dalamJeda) { s.dalamJeda = true; s.tJedaMulai = now; } return; }
  if (s.dalamJeda) { s.jedaTotal += (uint32_t)(now - s.tJedaMulai); s.dalamJeda = false; }
  if (lewat(now, s.tAds, PERIODE_ADS_MS))   { s.tAds = now;  bacaAds(s, now); }
  if (lewat(now, s.tSoil, PERIODE_SOIL_MS)) { s.tSoil = now; bacaTanah(s); }
  if (lewat(now, s.tHc, PERIODE_HC_MS))     { s.tHc = now;   bacaHc(s, now); }
  if (lewat(now, s.tDht, PERIODE_DHT_MS))   { s.tDht = now;  bacaDht(s, now); }
  sensorEvaluasi(now);
}
