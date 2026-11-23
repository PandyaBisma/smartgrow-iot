// =============================================================================
//  aktuator.h  -  satu-satunya pintu ke relai pompa dan PWM kipas
//
//  Pengaman di sini berlaku untuk SEMUA mode (otomatis, manual, uji relai):
//    - P1 dan P2 (dua pompa irigasi) tidak pernah menyala bersamaan.
//    - Komunikasi relai (PCF8574, I2C): perintah dianggap BERHASIL hanya bila PCF8574 men-ACK.
//        mask    = keadaan relai TERKONFIRMASI (yang dilaporkan di log / data IoT)
//        diminta = keadaan yang dikehendaki logika kendali
//      Bila pengiriman gagal: relaiOk = false (status relai TIDAK DIKETAHUI), logika diminta mematikan semua
//      pompa, perintah ON baru DITOLAK, dan "semua OFF" dikirim ulang tiap RELAI_ULANG_MS sampai diterima.
//      OFF tidak pernah dicatat sebagai berhasil sebelum PCF8574 men-ACK.
//    - Keadaan relai ditulis ulang tiap RELAI_SEGAR_MS agar putus komunikasi terdeteksi walau tidak ada perintah.
//  Setiap perubahan dicatat sebagai baris EVT di Serial.
// =============================================================================
#pragma once

struct Aktuator {
  uint8_t  mask;                 // terkonfirmasi: bit (k-1) = pompa k ON
  uint8_t  diminta;              // dikehendaki logika
  bool     relaiOk;              // false = gangguan komunikasi relai
  uint32_t onSejak[6], offSejak[6];
  uint32_t tSegar, tCoba, gagalSejak; uint16_t nGagal;
  uint8_t  pwm;
  Aktuator() : mask(0), diminta(0), relaiOk(true), tSegar(0), tCoba(0), gagalSejak(0), nGagal(0), pwm(0) {
    for (uint8_t k = 0; k < 6; k++) { onSejak[k] = 0; offSejak[k] = 0; }
  }
  bool aktif(uint8_t k) const { return (diminta >> (k - 1)) & 1u; }       // keadaan yang dikehendaki logika
};
static Aktuator g_akt;

// Pengiriman ke PCF8574 gagal: status relai tidak diketahui; yang dikehendaki = semua OFF.
static void aktGangguan(uint32_t now, const char* apa) {
  if (g_akt.relaiOk) {
    g_akt.relaiOk = false; g_akt.gagalSejak = now; g_akt.nGagal = 0; g_akt.tCoba = now;
    logEvt("RELAI;GANGGUAN;%s;status relai TIDAK DIKETAHUI (terakhir terkonfirmasi 0x%02X);perintah pompa baru ditahan", apa, g_akt.mask);
  }
  for (uint8_t k = 1; k <= 6; k++) if (g_akt.aktif(k)) g_akt.offSejak[k - 1] = now;
  g_akt.diminta = 0;
}

// Dipanggil sekali di setup() setelah halInit(): memastikan PCF8574 menjawab dan semua relai OFF.
static void aktInit(uint32_t now) {
  g_akt.tSegar = now;
  if (!halRelayMask(0)) aktGangguan(now, "PCF8574 tidak men-ACK saat start");
}

// Mengembalikan false bila perintah ditolak (pengaman) atau tidak diterima PCF8574.
static bool aktSet(uint8_t k, bool on, uint32_t now, const char* alasan) {
  if (k < 1 || k > 6) return false;
  if (g_akt.aktif(k) == on) return true;
  if (on && !g_akt.relaiOk) {
    logEvt("POMPA;P%u;DITOLAK;gangguan komunikasi relai (status relai tidak diketahui);%s", k, alasan);
    return false;
  }
  if (on && ((k == 1 && g_akt.aktif(2)) || (k == 2 && g_akt.aktif(1)))) {
    logEvt("POMPA;P%u;DITOLAK;P1 dan P2 tidak boleh menyala bersamaan;%s", k, alasan);
    return false;
  }
  uint8_t bit = (uint8_t)(1u << (k - 1));
  uint8_t baru = on ? (uint8_t)(g_akt.diminta | bit) : (uint8_t)(g_akt.diminta & ~bit);
  if (!g_akt.relaiOk) {                                            // hanya OFF yang sampai sini: dicatat sebagai BELUM terkonfirmasi
    g_akt.diminta = baru; g_akt.offSejak[k - 1] = now;
    logEvt("POMPA;P%u;OFF_BELUM_TERKONFIRMASI;gangguan komunikasi relai;%s", k, alasan);
    return true;
  }
  if (!halRelayMask(baru)) {
    char t[64]; snprintf(t, sizeof(t), "perintah P%u %s tidak diterima PCF8574", k, on ? "ON" : "OFF");
    aktGangguan(now, t);
    logEvt("POMPA;P%u;%s_GAGAL_KIRIM;%s", k, on ? "ON" : "OFF", alasan);
    return false;
  }
  g_akt.diminta = baru; g_akt.mask = baru;
  if (on) g_akt.onSejak[k - 1] = now; else g_akt.offSejak[k - 1] = now;
  if (!on && k >= 2) sensorTundaLevel(now);                       // P2..P6 memengaruhi tandon 2
  logEvt("POMPA;P%u;%s;%s", k, on ? "ON" : "OFF", alasan);
  return true;
}

static void aktSemuaOff(uint32_t now, const char* alasan) {
  for (uint8_t k = 1; k <= 6; k++) aktSet(k, false, now, alasan);
}

// Dipanggil tiap iterasi loop(), sebelum logika kendali.
static void aktSinkron(uint32_t now) {
  if (g_akt.relaiOk) {
    if (!lewat(now, g_akt.tSegar, RELAI_SEGAR_MS)) return;
    g_akt.tSegar = now;
    if (!halRelayMask(g_akt.diminta)) aktGangguan(now, "penyegaran status relai: PCF8574 tidak men-ACK");
    return;
  }
  if (!lewat(now, g_akt.tCoba, RELAI_ULANG_MS)) return;
  g_akt.tCoba = now; if (g_akt.nGagal < 65535) g_akt.nGagal++;
  if (!halRelayMask(0)) return;                                    // selama gangguan, yang dikehendaki selalu semua OFF
  uint8_t lama = g_akt.mask;
  g_akt.mask = 0; g_akt.diminta = 0; g_akt.relaiOk = true; g_akt.tSegar = now;
  for (uint8_t k = 1; k <= 6; k++) if ((lama >> (k - 1)) & 1u) logEvt("POMPA;P%u;OFF;terkonfirmasi setelah komunikasi relai pulih", k);
  if (lama & 0x3E) sensorTundaLevel(now);
  logEvt("RELAI;PULIH;semua pompa OFF terkonfirmasi;lama gangguan %lu ms;percobaan=%u", (unsigned long)(now - g_akt.gagalSejak), g_akt.nGagal);
}

static void aktKipas(uint8_t pwm) {
  g_akt.pwm = pwm;
  halKipasPwm(0, pwm);
  halKipasPwm(1, pwm);
}
