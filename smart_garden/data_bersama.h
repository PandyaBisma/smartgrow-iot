// =============================================================================
//  data_bersama.h  -  SATU struct data yang diperbarui program kendali dan dibaca modul IoT
//
//  Program kendali (core 1, loop()) menulis g_data lewat isiDataBersama().
//  Modul IoT (Pandya, task di core 0) MEMBACA hanya lewat salinData(), yang menyalin seluruh
//  struct dalam satu bagian kritis sehingga nilainya selalu konsisten (tidak setengah-baru).
//  Nilai tidak tersedia = NAN. Pandya tidak boleh menulis ke g_data.
// =============================================================================
#pragma once
#include <stdint.h>
#include <string.h>

struct DataSistem {
  uint32_t ms;               // millis() saat struct diperbarui
  uint8_t  mode;             // 0 = otomatis, 1 = manual
  uint8_t  proses;           // 0 idle, 1 irigasi, 2 refill, 3 dosing
  // sensor
  float suhuUdara, rhUdara;  // rata-rata dua DHT22 (C, %)
  float tanah[3];            // kelembapan media tingkat 1..3 (%)
  float tanahRata;           // rata-rata tiga tingkat (%)
  float tds;                 // ppm (sudah dikompensasi suhu acuan)
  float ph;                  // pembacaan sensor
  float phLogika;            // pH yang dipakai logika (dibekukan saat mixer menyala dan 60 s sesudahnya)
  float levelPersen;         // level larutan tandon 2 (%)
  // keluaran FIS
  float zKipas, zIrigasi, zDosing, zRefill;
  float dutyKipas;           // %
  uint8_t pwmKipas;          // 0..255
  // aktuator
  uint8_t pompaAktif;        // bit (k-1) = pompa k menyala
  // status
  uint8_t tandonSiap;        // 1 = larutan layak untuk irigasi P2
  uint8_t refillGagal;       // 1 = pengisian melewati batas waktu (terkunci sampai reset menu)
  uint8_t dosingGagal;       // 1 = dosing sudah N_maks siklus tetapi TDS belum naik
  uint8_t nPulsaDosing;      // siklus dosing berturut-turut yang sedang berjalan
  float   mlA, mlB;          // volume kumulatif nutrisi A dan B yang didosing (mL, dari persamaan debit)
  uint16_t perintahOk, perintahTolak;   // jumlah perintah dari IoT yang dijalankan / ditolak sejak hidup
  uint8_t relaiOk;           // 1 = komunikasi relai normal; 0 = GANGGUAN: pompaAktif TIDAK dapat dipercaya (status relai tidak diketahui)
  uint8_t statusSensor[4];   // [DHT1, DHT2, ADS1115 (pH+TDS), HC-SR04 (level)]: 0 belum ada, 1 baru, 2 lama (1 bacaan terlewat), 3 gagal
  uint8_t dosingTahan;       // 1 = siklus dosing sedang ditahan (syarat dilanggar / sensor tidak valid / relai gangguan)
};

// Fungsi yang disediakan program kendali
void salinData(DataSistem& tujuan);
                // baca data (salinan konsisten)
bool iotPerintah(const char* teks);                // kirim perintah teks ke alat (lihat KONTRAK_DATA_IoT.md); false bila antrean penuh

// Fungsi yang disediakan tab IoT (iot_pandya.ino)
void iotMulai();                                   // dipanggil sekali dari setup()
void iotTugasPeriodik(const DataSistem& data);     // dipanggil tiap IOT_PERIODE_MS dari task core 0

#ifdef ARDUINO_ARCH_ESP32
  static portMUX_TYPE g_dataMux = portMUX_INITIALIZER_UNLOCKED;
  #define DATA_MASUK()  portENTER_CRITICAL(&g_dataMux)
  #define DATA_KELUAR() portEXIT_CRITICAL(&g_dataMux)
#else
  #define DATA_MASUK()
  #define DATA_KELUAR()
#endif

static DataSistem g_data;

void salinData(DataSistem& tujuan) {
  DATA_MASUK();
  tujuan = g_data;
  DATA_KELUAR();
}

// ---- antrean perintah dari IoT -> program kendali (aman lintas task; dieksekusi di loop() core 1)
#define IOT_ANTRIAN_N   4
#define IOT_PERINTAH_LEN 40
static char    g_iotAntrian[IOT_ANTRIAN_N][IOT_PERINTAH_LEN];
static uint8_t g_iotKepala = 0, g_iotEkor = 0;

bool iotPerintah(const char* teks) {
  size_t n = teks ? strlen(teks) : 0;
  if (n == 0 || n >= IOT_PERINTAH_LEN) return false;
  bool ok = false;
  DATA_MASUK();
  uint8_t next = (uint8_t)((g_iotKepala + 1) % IOT_ANTRIAN_N);
  if (next != g_iotEkor) { strcpy(g_iotAntrian[g_iotKepala], teks); g_iotKepala = next; ok = true; }
  DATA_KELUAR();
  return ok;
}
static bool iotAmbil(char* tujuan) {
  bool ada = false;
  DATA_MASUK();
  if (g_iotEkor != g_iotKepala) { strcpy(tujuan, g_iotAntrian[g_iotEkor]); g_iotEkor = (uint8_t)((g_iotEkor + 1) % IOT_ANTRIAN_N); ada = true; }
  DATA_KELUAR();
  return ada;
}
