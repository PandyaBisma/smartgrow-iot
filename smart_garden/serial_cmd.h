// =============================================================================
//  serial_cmd.h  -  log Serial (DATA berkala) dan perintah teks lewat Serial Monitor (115200, Newline)
//
//  Perintah:  help | status | fis | tandai TEKS | mode auto|manual | pump N on|off | pulse N DETIK
//             fan PERSEN | uji | reset refill|dosing
//  Perintah pompa/kipas/uji hanya diterima pada mode manual.
// =============================================================================
#pragma once
#include <string.h>
#include <stdlib.h>

static uint32_t g_tLog = 0;
static char     g_cmd[40];
static uint8_t  g_cmdN = 0;

static void serialHeader() {
  Serial.println(F("HDR;ms;mode;proses;suhu;rh;tanah1;tanah2;tanah3;tds;ph_sensor;ph_logika;level;zKipas;zIrigasi;zDosing;zRefill;duty;pwm;pompaMask;tandonSiap;refillGagal;dosingGagal;nPulsa;mlA;mlB;relaiOk;sensor;dosingTahan"));
}

static void serialData(uint32_t now) {
  const Sensor& s = g_sensor;
  Serial.printf("DATA;%lu;%u;%u;%.2f;%.2f;%.1f;%.1f;%.1f;%.1f;%.2f;%.2f;%.1f;%.2f;%.2f;%.2f;%.2f;%.1f;%u;%u;%u;%u;%u;%u;%.2f;%.2f;%u;%u%u%u%u;%u\n",
                (unsigned long)now, g_k.mode, (unsigned)g_k.proses,
                s.suhuRata, s.rhRata, s.soil[0], s.soil[1], s.soil[2], s.tds, s.ph, g_k.phLogika, s.level,
                g_k.zKipas, g_k.zIrigasi, g_k.zDosing, g_k.zRefill, g_k.duty, g_k.pwm, g_akt.mask,
                tandonSiap() ? 1u : 0u, g_k.rfGagal ? 1u : 0u, g_k.dosingGagal ? 1u : 0u, g_k.nPulsa, g_k.mlA, g_k.mlB,
                g_akt.relaiOk ? 1u : 0u, s.status[SN_DHT1], s.status[SN_DHT2], s.status[SN_ADS], s.status[SN_HC], g_k.dTahan ? 1u : 0u);
}

static void serialBantuan() {
  Serial.println(F("Perintah: help | status | fis | tandai TEKS | mode auto|manual | pump N on|off | pulse N DETIK | fan PERSEN | uji | reset refill|dosing"));
}

static uint16_t g_perintahOk = 0, g_perintahTolak = 0;

// Dipakai bersama oleh Serial dan antrean IoT. Mengembalikan true bila perintah dikenal dan dijalankan.
static bool serialProsesPerintah(char* c, uint32_t now) {
  if (!strcmp(c, "help")) { serialBantuan(); return true; }
  if (!strcmp(c, "status")) { serialData(now); return true; }
  if (!strcmp(c, "fis")) {
    const Sensor& s = g_sensor;
    Serial.printf("FIS;kipas(T=%.2f,RH=%.2f)=%.3f;irigasi(T=%.2f,Tanah=%.2f)=%.3f;fertigasi(TDS=%.1f,pH=%.2f,L=%.1f)=dosing %.3f/refill %.3f\n",
                  s.suhuRata, s.rhRata, g_k.zKipas, s.suhuRata, s.soilRata, g_k.zIrigasi, s.tds, g_k.phLogika, s.level, g_k.zDosing, g_k.zRefill);
    return true;
  }
  if (!strncmp(c, "tandai ", 7)) { logEvt("TANDA;%s", c + 7); return true; }       // penanda waktu untuk laporan (mis. "media dikeringkan")
  if (!strcmp(c, "mode auto"))   { kontrolSetMode(0, now); return true; }
  if (!strcmp(c, "mode manual")) { kontrolSetMode(1, now); return true; }
  if (!strncmp(c, "pump ", 5)) {
    int k = atoi(c + 5); const char* p = strchr(c + 5, ' ');
    if (k >= 1 && k <= 6 && p && (!strcmp(p + 1, "on") || !strcmp(p + 1, "off"))) {
      if (kontrolManualPompa((uint8_t)k, !strcmp(p + 1, "on"), now)) return true;
      Serial.println(g_akt.relaiOk ? F("ERR;ditolak (bukan mode manual / interlock / uji berjalan)") : F("ERR;ditolak: gangguan komunikasi relai, perintah pompa ditahan"));
      return false;
    }
  }
  if (!strncmp(c, "pulse ", 6)) {
    int k = 0; double dt = 0;
    if (sscanf(c + 6, "%d %lf", &k, &dt) == 2 && k >= 1 && k <= 6 && dt >= 0.1 && dt <= MANUAL_MAKS_ON_MS / 1000.0) {
      if (kontrolManualPulsa((uint8_t)k, (uint32_t)(dt * 1000.0 + 0.5), now)) return true;
      Serial.println(g_akt.relaiOk ? F("ERR;ditolak (bukan mode manual / interlock / uji berjalan)") : F("ERR;ditolak: gangguan komunikasi relai, perintah pompa ditahan"));
      return false;
    }
  }
  if (!strncmp(c, "fan ", 4)) {
    int p = atoi(c + 4);
    if (g_k.mode != 1) { Serial.println(F("ERR;kipas manual hanya pada mode manual")); return false; }
    if (p >= 0 && p <= 100) { kontrolManualKipas((uint8_t)p, now); return true; }
  }
  if (!strcmp(c, "uji")) { if (g_k.mode == 1) { kontrolMulaiUji(now); return true; } Serial.println(F("ERR;uji relai hanya pada mode manual")); return false; }
  if (!strcmp(c, "reset refill")) { kontrolResetRefill(); return true; }
  if (!strcmp(c, "reset dosing")) { kontrolResetDosing(); return true; }
  Serial.println(F("ERR;perintah tidak dikenal (ketik help)"));
  return false;
}

static void serialUpdate(uint32_t now) {
  char ic[IOT_PERINTAH_LEN];
  if (iotAmbil(ic)) {                                          // perintah dari IoT (satu per iterasi loop)
    logEvt("PERINTAH;IOT;%s", ic);
    if (serialProsesPerintah(ic, now)) g_perintahOk++; else { g_perintahTolak++; logEvt("PERINTAH;IOT;DITOLAK;%s", ic); }
  }
  while (Serial.available()) {
    int ch = Serial.read();
    if (ch == '\n' || ch == '\r') {                           // CR, LF, atau CRLF (terminal `screen` mengirim CR); baris kosong diabaikan
      g_cmd[g_cmdN] = 0;
      if (g_cmdN) serialProsesPerintah(g_cmd, now);
      g_cmdN = 0;
    } else if (g_cmdN < sizeof(g_cmd) - 1) g_cmd[g_cmdN++] = (char)ch;
  }
  if (lewat(now, g_tLog, PERIODE_LOG_MS)) { g_tLog = now; serialData(now); }
}
