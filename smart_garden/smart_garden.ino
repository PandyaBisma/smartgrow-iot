// =============================================================================
//  smart_garden.ino  -  Smart Vertical Garden selada: kendali fuzzy Sugeno (mode otomatis + manual/uji)
//  Board: "ESP32 Dev Module" (core Arduino-ESP32 3.x). Serial Monitor 115200, Newline.
//
//  Urutan loop (non-blocking, tanpa delay):
//    sensor -> kontrol (FIS, irigasi, refill, dosing, manual) -> menu/LCD -> Serial -> data bersama (IoT)
//  Logika kendali TIDAK memanggil perangkat keras langsung; semua lewat hal.h (hal_esp32.h).
// =============================================================================
// Library MQTT (modul IoT Pandya) harus dikenal SEBELUM deklarasi fungsi otomatis Arduino IDE, kalau tidak tipe
// MQTTClient di tab IoT dianggap belum dideklarasikan. Dilewati bila library tidak terpasang / bukan ESP32.
#if defined(ARDUINO_ARCH_ESP32) && defined(__has_include)
#  if __has_include(<MQTT.h>)
#    include <MQTT.h>
#  endif
#endif
#include "konfigurasi.h"
#include "hal.h"
#include "log.h"
#include "fuzzy_sugeno.h"
#include "data_bersama.h"
#include "sensor.h"
#include "aktuator.h"
#include "kontrol.h"
#include "menu.h"
#include "serial_cmd.h"

static uint32_t g_tData = 0;

// Salin keadaan terkini ke struct bersama (dibaca modul IoT lewat salinData()).
static void isiDataBersama(uint32_t now) {
  if (!lewat(now, g_tData, PERIODE_DATA_MS)) return;
  g_tData = now;
  DataSistem d;
  const Sensor& s = g_sensor;
  d.ms = now; d.mode = g_k.mode; d.proses = (uint8_t)g_k.proses;
  d.suhuUdara = s.suhuRata; d.rhUdara = s.rhRata;
  for (uint8_t i = 0; i < 3; i++) d.tanah[i] = s.soil[i];
  d.tanahRata = s.soilRata; d.tds = s.tds; d.ph = s.ph; d.phLogika = (float)g_k.phLogika; d.levelPersen = s.level;
  d.zKipas = (float)g_k.zKipas; d.zIrigasi = (float)g_k.zIrigasi; d.zDosing = (float)g_k.zDosing; d.zRefill = (float)g_k.zRefill;
  d.dutyKipas = (float)g_k.duty; d.pwmKipas = g_k.pwm; d.pompaAktif = g_akt.mask;
  d.tandonSiap = tandonSiap() ? 1 : 0; d.refillGagal = g_k.rfGagal ? 1 : 0; d.dosingGagal = g_k.dosingGagal ? 1 : 0;
  d.nPulsaDosing = g_k.nPulsa; d.mlA = (float)g_k.mlA; d.mlB = (float)g_k.mlB;
  d.perintahOk = g_perintahOk; d.perintahTolak = g_perintahTolak;
  d.relaiOk = g_akt.relaiOk ? 1 : 0; d.dosingTahan = g_k.dTahan ? 1 : 0;
  for (uint8_t i = 0; i < SN_N; i++) d.statusSensor[i] = s.status[i];
  DATA_MASUK();
  g_data = d;
  DATA_KELUAR();
}

void setup() {
  Serial.begin(115200);
  halInit();                                        // relai OFF, PWM 0 lebih dulu
  Serial.printf("\nINFO;%s;mulai\n", VERSI_PROGRAM);
  serialHeader();
  serialBantuan();
  uint32_t now = halMillis();
  aktInit(now);                                     // PCF8574 harus menjawab (ACK); bila tidak: status relai tidak diketahui
  g_tLog = g_tData = g_k.tBoot = now;
  g_sensor.tDht = g_sensor.tSoil = g_sensor.tHc = g_sensor.tAds = now - 100000UL;   // baca segera di loop pertama
  iotMulai();
}

void loop() {
  uint32_t now = halMillis();
  sensorUpdate(now, kontrolTundaSensor());
  aktSinkron(now);
  kontrolUpdate(now);
  menuUpdate(now);
  serialUpdate(now);
  isiDataBersama(now);
}
