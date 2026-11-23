// =============================================================================
//  konfigurasi.h  -  SEMUA konstanta sistem ada di sini (pin, waktu, kalibrasi, batas).
//  Ubah nilai di file ini saja; file lain tidak berisi angka rancangan.
//  Tanda [ASUMSI] = nilai belum berasal dari pengukuran/dokumen; periksa saat pengujian.
// =============================================================================
#pragma once
#include <stdint.h>
#include <math.h>

#define VERSI_PROGRAM "SG-1.3"

// ----------------------------------------------------------------------------- pin
static const uint8_t  PIN_I2C_SDA = 21, PIN_I2C_SCL = 22;
static const uint8_t  PIN_DHT[2]  = {17, 16};
static const uint8_t  PIN_SOIL[3] = {36, 39, 34};         // ADC1 (tingkat 1, 2, 3)
static const uint8_t  PIN_TRIG = 26, PIN_ECHO = 25;       // HC-SR04 tandon 2
static const uint8_t  PIN_ENC_CLK = 32, PIN_ENC_DT = 33, PIN_ENC_SW = 13;   // KY-040
static const uint8_t  PIN_KIPAS[2] = {18, 19};            // kanal MOSFET 1 dan 2 (2 kipas per kanal)
static const uint8_t  ALAMAT_ADS = 0x48, ALAMAT_PCF = 0x20, ALAMAT_LCD = 0x27;
static const uint32_t I2C_CLOCK_HZ = 100000;              // 100 kHz: batas PCF8574 (datasheet NXP: SCL 0-100 kHz, Standard-mode); LCD dan ADS1115 ikut karena satu bus
static const uint32_t FREK_PWM_HZ  = 25000;               // 25 kHz, resolusi 8 bit (fuzzy_sugeno.h: PWM_BIT)
static const bool     ENCODER_BALIK_ARAH = false;         // true bila putaran terasa terbalik
static const int8_t   ENCODER_TRANSISI_PER_KLIK = 4;      // KY-040 umumnya 4 transisi per klik; ubah ke 2 bila satu klik melompat dua item

// Pompa k (1..6) = bit (k-1) pada PCF8574, relai aktif LOW (Tabel 3.4):
//   P1 irigasi air (tandon 1)   P2 irigasi larutan (tandon 2)   P3 refill tandon 1 -> 2
//   P4 mixer                    P5 dosing nutrisi A             P6 dosing nutrisi B

// ----------------------------------------------------------------------------- periode tugas (ms)
static const uint32_t PERIODE_DHT_MS  = 2500;
static const uint32_t PERIODE_SOIL_MS = 500;
static const uint32_t PERIODE_HC_MS   = 500;
static const uint32_t PERIODE_ADS_MS  = 300;
static const uint32_t PERIODE_FIS_MS  = 1000;             // evaluasi tiga FIS
static const uint32_t PERIODE_LOG_MS  = 5000;             // baris DATA di Serial
static const uint32_t PERIODE_DATA_MS = 100;              // pembaruan struct data bersama (IoT)
static const uint32_t PERIODE_LCD_MS  = 200;              // satu baris LCD per pembaruan

static const uint32_t WARMUP_AWAL_MS = 6000;              // sejak hidup: belum ada proses dimulai (filter 10 sampel tanah butuh 4,5 s)

// ----------------------------------------------------------------------------- validitas bacaan sensor
// Umur bacaan = waktu sejak pembacaan valid terakhir (jeda pembacaan yang disengaja, mis. saat pulsa dosing, tidak dihitung).
//   umur <= FAKTOR_UMUR_BARU  x periode baca : BARU
//   umur <= FAKTOR_UMUR_BATAS x periode baca : LAMA  (satu pembacaan yang terlewat ditoleransi)
//   lebih dari itu / belum pernah valid       : GAGAL / BELUM -> tidak dipakai untuk keputusan dosing, P2, P3
static const double   FAKTOR_UMUR_BARU  = 1.5;            // [ASUMSI]
static const double   FAKTOR_UMUR_BATAS = 2.5;            // [ASUMSI] dua pembacaan berturut-turut gagal (umur > 2 periode + jitter)

// ----------------------------------------------------------------------------- komunikasi relai (PCF8574)
static const uint32_t RELAI_SEGAR_MS = 1000;              // keadaan relai ditulis ulang tiap sekian ms (mendeteksi putus komunikasi walau tak ada perintah)
static const uint32_t RELAI_ULANG_MS = 500;               // selama gangguan: coba kirim "semua OFF" tiap sekian ms

// ----------------------------------------------------------------------------- penyaringan
static const uint8_t  N_MA      = 10;                     // moving average sensor analog (persamaan 3.1)
static const uint8_t  N_MEDIAN  = 7;                      // median jarak HC-SR04

// ----------------------------------------------------------------------------- kalibrasi sensor
// ADS1115 gain +-4,096 V, 16 bit bertanda (persamaan 3.2)
static const double   ADS_VOLT_PER_COUNT = 4.096 / 32768.0;

// TDS: interpolasi linear sepotong-sepotong, tegangan (V) -> ppm (Tabel 3.5, suhu 30 C)
static const double   TDS_V[5]   = {0.0214, 0.3674, 0.5765, 1.5515, 2.2533};
static const double   TDS_PPM[5] = {5.0, 131.0, 192.0, 568.0, 970.0};
static const double   KOEF_SUHU_TDS = 0.02;               // persamaan (2.6)
static const double   SUHU_ACUAN_TDS_C = 30.0;
static const double   SUHU_LARUTAN_C = 30.0;              // diisi manual (tidak ada sensor suhu air)

// pH: pH = a*V + b (persamaan 3.4)
static const double   PH_A = -6.0258, PH_B = 16.2305;

// Kelembapan tanah: ADC (menaik) -> persen, per sensor (Tabel 3.7; 100%, 75%, 50%, 25%, 0%)
static const double   SOIL_ADC[3][5] = {{1050, 1100, 1185, 1590, 3278},
                                        {1095, 1130, 1230, 1600, 3290},
                                        {1045, 1080, 1185, 1570, 3272}};
static const double   SOIL_PCT[5]    = {100, 75, 50, 25, 0};

// Level tandon 2 (HC-SR04)
static const double   KECEPATAN_SUARA_CM_US = (331.3 + 0.606 * 28.0) / 10000.0;   // 28 C tetap, cm per mikrodetik
static const double   D_KOSONG_CM   = 47.15;              // jarak sensor ke dasar tandon (terukur)
static const double   TINGGI_OPERASI_CM = 24.0;           // tinggi larutan maksimum operasi = 100%
static const double   JARAK_MIN_CM = 2.0, JARAK_MAX_CM = 100.0;   // di luar ini dianggap tidak valid
static const uint32_t TUNDA_LEVEL_MS = 5000;              // abaikan HC-SR04 setelah pompa tandon 2 mati
static const double   TANDON_R_BAWAH_CM = 12.0;           // silinder terpancung: diameter bawah 24 cm
static const double   TANDON_R_ATAS_CM  = 14.5;           //                       diameter atas 29 cm
static const double   TANDON_TINGGI_DALAM_CM = 28.0;

// ----------------------------------------------------------------------------- logika pengolah keluaran
// Irigasi: durasi dari z memakai K_IRIGASI_S_PER_Z, RASIO_P1_P2, MIN_POMPA_S (fuzzy_sugeno.h)
static const uint32_t JEDA_IRIGASI_MS = 90000;            // [ASUMSI] jeda antarpenyiraman (BAB III: 10 s)

// Syarat larutan layak / dosing diizinkan (Tabel 3.13)
static const double   TDS_LAYAK_MIN = 450, TDS_LAYAK_MAX = 600;
static const double   PH_LAYAK_MIN = 5.5, PH_LAYAK_MAX = 6.5;
// pH sebagai pengunci keras (sesuai Simulink dan Tabel 3.13: pH 5,5-6,5). Alat TIDAK punya pengatur pH, jadi pH awal
// larutan harus diatur MANUAL sebelum uji; di luar rentang, dosing tidak mulai dan P2 tidak dipilih.
// 1 = pH jadi syarat (BAWAAN, sama dengan BAB III). 0 = pH hanya dipantau (tetap masuk FIS, LCD, log), tidak menahan
// dosing / memblokir P2 -> pakai HANYA bila pH tidak mungkin diatur, dan BAB III + Simulink ikut diubah.
#ifndef SG_PH_KUNCI_DOSING
#define SG_PH_KUNCI_DOSING 1
#endif
#ifndef SG_PH_KUNCI_P2
#define SG_PH_KUNCI_P2 1
#endif
static const bool     PH_KUNCI_DOSING = SG_PH_KUNCI_DOSING;
static const bool     PH_KUNCI_P2     = SG_PH_KUNCI_P2;
static const double   LEVEL_LAYAK_MIN_PCT = 40;

// Refill (P3)
static const double   REFILL_ON_Z = 50;                   // perintah refill >= ini memulai pengisian
static const double   REFILL_TARGET_PCT = 75;             // berhenti bila level >= ini
static const double   DEBIT_P3_ML_S = 36.57;              // debit nominal P3
static const double   DEBIT_P3_MIN_ML_S = 35.85;          // debit terendah, dasar batas waktu
static const double   REFILL_TMAX_FAKTOR = 1.3;           // batas waktu = faktor x waktu perkiraan

// Dosing (P5 lalu P6, bergantian), mixer P4
static const double   KD_DOSING_S_PER_Z = 0.02;           // persamaan (3.9)
static const double   T_DOSIS_MAKS_S = 0.5;               // lebar pulsa maksimum per pompa
static const double   T_DOSIS_MIN_S  = 0.1;               // [ASUMSI] pulsa lebih pendek diabaikan
static const uint8_t  N_DOSIS_MAKS   = 3;                 // jumlah siklus dosing berturut-turut sebelum "dosing gagal"
static const uint32_t ADUK_MS        = 300000;            // mixer menyala setelah pulsa terakhir
static const uint32_t PH_TUNGGU_MS   = 60000;             // pH/TDS dinilai ulang sekian lama setelah mixer mati
// Debit P5 dan P6 (persamaan kalibrasi): V (mL) = a * t (s) + b
static const double   P5_A = 32.341, P5_B = 1.299;
static const double   P6_A = 31.794, P6_B = 0.916;

// Manual / uji
static const uint32_t MANUAL_MAKS_ON_MS = 30000;          // pompa manual mati otomatis (tekanan P1/P2 tinggi)
static const uint32_t MANUAL_BALIK_OTO_MS = 600000;       // [ASUMSI] mode manual tanpa aktivitas (menu/Serial/IoT) sekian lama -> kembali otomatis; 0 = nonaktif
static const uint32_t UJI_RELAI_MS = 2000;                // menu uji relai: tiap pompa menyala sekian lama
static const uint32_t TOMBOL_DEBOUNCE_MS = 30;
static const uint32_t TOMBOL_TAHAN_MS = 800;              // tekan lama = kembali
static const uint32_t MENU_TIMEOUT_MS = 60000;            // layar kembali ke beranda bila tidak disentuh

// IoT (tab Pandya)
static const uint32_t IOT_PERIODE_MS = 1000;
