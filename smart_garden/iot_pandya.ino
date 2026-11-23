// =============================================================================
//  iot_pandya.ino  -  TAB MILIK PANDYA (modul IoT): ESP32 -> EMQX Cloud Serverless (MQTT over TLS, QoS 1)
//
//  Aturan kontrak data:
//   - Satu-satunya sumber data adalah struct DataSistem (lihat data_bersama.h), diperbarui program kendali
//     tiap 100 ms. Tab ini hanya MEMBACA (lewat parameter  data , yang sudah berupa salinan konsisten).
//   - JANGAN menulis ke g_data, JANGAN memanggil fungsi aktuator/kontrol, JANGAN memakai delay() di loop().
//   - Fungsi iotTugasPeriodik() berjalan di TASK TERPISAH pada CORE 0 (bersama WiFi), tiap IOT_PERIODE_MS.
//     Program kendali berjalan di core 1 (loop()) dan tidak terganggu oleh WiFi.
//   - Nilai tidak tersedia = NAN. Bit pompaAktif: bit (k-1) = pompa k menyala.
//
//  Library: "MQTT" oleh Joel Gaehwiler (256dpi/arduino-mqtt). Core: Arduino-ESP32 3.x
//  Catatan: iotTask() tidak diubah. Karena TLS butuh memori, stack task dinaikkan 8192 -> 12288 di iotMulai().
//  Jangan simpan iot.ino lama bersamaan dengan tab ini (iotMulai() akan terdefinisi ganda).
// =============================================================================

#ifdef ARDUINO_ARCH_ESP32
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <MQTT.h>
#include <time.h>

// ------------------------- KONFIGURASI (ISI BAGIAN INI) -------------------------
// Identitas Modul ESP: "esp_1" untuk Section 1, "esp_2" untuk Section 2, dst.
static const char*    IOT_ESP_ID = "esp_1";

static const char* IOT_WIFI_SSID = "NAMA_WIFI";
static const char* IOT_WIFI_PASS = "PASSWORD_WIFI";

// EMQX Cloud Serverless: hanya TLS, port 8883. Ambil dari halaman Overview deployment.
static const char*    IOT_BROKER = "xxxxxxxx.ala.asia-southeast1.emqxsl.com";
static const uint16_t IOT_PORT   = 8883;
static const char*    IOT_USER   = "USERNAME_EMQX";   // Access Control > Client Authentication
static const char*    IOT_PASS   = "PASSWORD_EMQX";

// CA certificate: unduh dari halaman Overview (atau https://assets.emqx.com/data/emqxsl-ca.crt),
// tempel seluruh isinya (termasuk BEGIN/END CERTIFICATE) di antara R"EOF( dan )EOF"
static const char* IOT_CA_CERT = R"EOF(
-----BEGIN CERTIFICATE-----
TEMPEL_ISI_SERTIFIKAT_CA_DI_SINI
-----END CERTIFICATE-----
)EOF";

static const char* IOT_TOPIC_TELEMETRI = "allaya/iot/telemetri";
static const char* IOT_TOPIC_STATUS    = "allaya/iot/status";     // online / offline (LWT, retained)
static const char* IOT_TOPIC_PERINTAH  = "allaya/iot/perintah";   // paket masuk

static const uint32_t IOT_TELEMETRI_MS  = 5000;    // telemetri tiap 5 detik (terlepas dari IOT_PERIODE_MS)
static const uint32_t IOT_WIFI_RETRY_MS = 10000;
static const uint32_t IOT_MQTT_RETRY_MS = 5000;
static const int      IOT_QOS           = 1;
// --------------------------------------------------------------------------------

static WiFiClientSecure g_iotNet;
static MQTTClient       g_iotMqtt(1024);

// status internal task IoT (hanya dipakai dari iotTugasPeriodik)
static bool     g_iotWifiPrev = false;
static uint32_t g_iotTWifi = 0, g_iotTMqtt = 0, g_iotTPub = 0, g_iotTWifiUp = 0;

// ---- penulis JSON sederhana (NaN/Inf -> null supaya JSON tetap valid) ----
static void jF(char* b, size_t n, size_t& p, const char* key, double v, int dec) {
  if (p >= n) return;
  int w = isfinite(v) ? snprintf(b + p, n - p, "\"%s\":%.*f,", key, dec, v)
                      : snprintf(b + p, n - p, "\"%s\":null,", key);
  if (w > 0) p += (size_t)w;
}
static void jI(char* b, size_t n, size_t& p, const char* key, long v) {
  if (p >= n) return;
  int w = snprintf(b + p, n - p, "\"%s\":%ld,", key, v);
  if (w > 0) p += (size_t)w;
}

// DIUBAH (perbaikan kompilasi): iotCallback dulu fungsi static bertipe MQTTClient*. Arduino IDE membuat
// deklarasi fungsi otomatis SEBELUM #include <MQTT.h> terbaca, sehingga muncul "MQTTClient was not declared".
// Isinya dipindah menjadi lambda di iotMulai() (lambda tidak diberi deklarasi otomatis). Perilaku sama.

static void iotKirimTelemetri(const DataSistem& d) {
  time_t t = time(nullptr);
  long ts = (t > 1700000000L) ? (long)t : 0;   // epoch UTC; 0 = jam belum sinkron

  char b[1024];
  size_t p = 0;
  b[p++] = '{';
  int w_id = snprintf(b + p, sizeof(b) - p, "\"esp_id\":\"%s\",", IOT_ESP_ID);
  if (w_id > 0) p += (size_t)w_id;
  jI(b, sizeof(b), p, "ts", ts);
  jI(b, sizeof(b), p, "ms", (long)d.ms);
  jI(b, sizeof(b), p, "mode", (long)d.mode);
  jI(b, sizeof(b), p, "proses", (long)d.proses);
  jF(b, sizeof(b), p, "suhu", d.suhuUdara, 1);
  jF(b, sizeof(b), p, "rh", d.rhUdara, 1);
  jF(b, sizeof(b), p, "tanah1", d.tanah[0], 1);
  jF(b, sizeof(b), p, "tanah2", d.tanah[1], 1);
  jF(b, sizeof(b), p, "tanah3", d.tanah[2], 1);
  jF(b, sizeof(b), p, "tanah_rata", d.tanahRata, 1);
  jF(b, sizeof(b), p, "tds", d.tds, 0);
  jF(b, sizeof(b), p, "ph", d.ph, 2);
  jF(b, sizeof(b), p, "ph_logika", d.phLogika, 2);
  jF(b, sizeof(b), p, "level", d.levelPersen, 1);
  jF(b, sizeof(b), p, "z_kipas", d.zKipas, 2);
  jF(b, sizeof(b), p, "z_irigasi", d.zIrigasi, 2);
  jF(b, sizeof(b), p, "z_dosing", d.zDosing, 2);
  jF(b, sizeof(b), p, "z_refill", d.zRefill, 2);
  jF(b, sizeof(b), p, "duty_kipas", d.dutyKipas, 1);
  jI(b, sizeof(b), p, "pwm_kipas", (long)d.pwmKipas);
  jI(b, sizeof(b), p, "pompa_mask", (long)d.pompaAktif);   // bit (k-1) = pompa k menyala
  jI(b, sizeof(b), p, "tandon_siap", (long)d.tandonSiap);
  jI(b, sizeof(b), p, "refill_gagal", (long)d.refillGagal);
  jI(b, sizeof(b), p, "dosing_gagal", (long)d.dosingGagal);
  jI(b, sizeof(b), p, "dosing_tahan", (long)d.dosingTahan);
  jI(b, sizeof(b), p, "n_pulsa", (long)d.nPulsaDosing);
  jF(b, sizeof(b), p, "ml_a", d.mlA, 1);
  jF(b, sizeof(b), p, "ml_b", d.mlB, 1);
  jI(b, sizeof(b), p, "perintah_ok", (long)d.perintahOk);
  jI(b, sizeof(b), p, "perintah_tolak", (long)d.perintahTolak);
  jI(b, sizeof(b), p, "relai_ok", (long)d.relaiOk);
  if (p < sizeof(b)) {
    int w = snprintf(b + p, sizeof(b) - p, "\"status_sensor\":[");
    if (w > 0) p += (size_t)w;
    for (uint8_t i = 0; i < SN_N && p < sizeof(b); i++) {
      w = snprintf(b + p, sizeof(b) - p, i ? ",%ld" : "%ld", (long)d.statusSensor[i]);
      if (w > 0) p += (size_t)w;
    }
    w = snprintf(b + p, sizeof(b) - p, "],");
    if (w > 0) p += (size_t)w;
  }
  jI(b, sizeof(b), p, "rssi", (long)WiFi.RSSI());
  if (p == 0 || p >= sizeof(b) - 1) { Serial.println("INFO;IOT;payload_terlalu_besar"); return; }
  b[p - 1] = '}';                              // ganti koma terakhir
  b[p] = '\0';

  // QoS 1: menunggu PUBACK (maks sesuai timeout di setOptions). Aman, ini task Core 0.
  if (!g_iotMqtt.publish(IOT_TOPIC_TELEMETRI, b, false, IOT_QOS)) {
    Serial.printf("INFO;IOT;publish_gagal;err=%d\n", (int)g_iotMqtt.lastError());
  }
}

static void iotSambungMqtt() {
  char id[32];
  snprintf(id, sizeof(id), "smartgarden-%s-%06X", IOT_ESP_ID, (uint32_t)(ESP.getEfuseMac() & 0xFFFFFF));
  Serial.println("INFO;IOT;mqtt_connect");
  g_iotMqtt.setWill(IOT_TOPIC_STATUS, "offline", true, 1);      // harus sebelum connect()
  if (g_iotMqtt.connect(id, IOT_USER, IOT_PASS)) {
    Serial.println("INFO;IOT;mqtt_ok");
    g_iotMqtt.publish(IOT_TOPIC_STATUS, "online", true, 1);
    g_iotMqtt.subscribe(IOT_TOPIC_PERINTAH, 1);
  } else {
    // returnCode: 4 = user/password salah, 5 = ditolak (autentikasi/ACL)
    Serial.printf("INFO;IOT;mqtt_gagal;err=%d;rc=%d\n", (int)g_iotMqtt.lastError(), (int)g_iotMqtt.returnCode());
  }
}
#endif  // ARDUINO_ARCH_ESP32

#ifdef ARDUINO_ARCH_ESP32
static void iotTask(void*) {
  for (;;) {
    DataSistem d;
    salinData(d);
    iotTugasPeriodik(d);
    vTaskDelay(pdMS_TO_TICKS(IOT_PERIODE_MS));
  }
}
#endif

void iotMulai() {
  // --- inisialisasi WiFi / MQTT (dipanggil sekali dari setup()) ---
#ifdef ARDUINO_ARCH_ESP32
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(IOT_WIFI_SSID, IOT_WIFI_PASS);
  g_iotTWifi = millis();

  g_iotNet.setCACert(IOT_CA_CERT);
  g_iotNet.setHandshakeTimeout(5);              // detik
  g_iotMqtt.begin(IOT_BROKER, IOT_PORT, g_iotNet);
  // callback paket masuk. Tanda "+" mengubah lambda tanpa capture menjadi pointer fungsi biasa; tanpa itu
  // pemanggilan ambigu (library punya dua versi onMessageAdvanced: pointer fungsi dan std::function).
  g_iotMqtt.onMessageAdvanced(+[](MQTTClient* client, char topic[], char bytes[], int length) {
    (void)client;
    char msg[64];
    int n = (length < (int)sizeof(msg) - 1) ? length : (int)sizeof(msg) - 1;
    memcpy(msg, bytes, n);
    msg[n] = '\0';
    Serial.printf("INFO;IOT;masuk;%s;%s\n", topic, msg);
    // Masukkan ke antrean perintah kendali sesuai KONTRAK_DATA_IoT.md (dieksekusi aman di loop core 1)
    iotPerintah(msg);
  });
  g_iotMqtt.setOptions(30, true, 5000);         // keepAlive 30 dtk, clean session, timeout 5000 ms

  xTaskCreatePinnedToCore(iotTask, "iot", 12288, nullptr, 1, nullptr, 0);   // core 0, stack 12 KB untuk TLS
#endif
}

void iotTugasPeriodik(const DataSistem& data) {
#ifdef ARDUINO_ARCH_ESP32
  uint32_t now = millis();
  bool wifiOk = (WiFi.status() == WL_CONNECTED);

  if (wifiOk != g_iotWifiPrev) {
    g_iotWifiPrev = wifiOk;
    if (wifiOk) {
      Serial.printf("INFO;IOT;wifi_ok;%s\n", WiFi.localIP().toString().c_str());
      g_iotTWifiUp = now;
      configTime(0, 0, "pool.ntp.org", "time.google.com");   // UTC; dibutuhkan validasi sertifikat TLS & ts
    } else {
      Serial.println("INFO;IOT;wifi_putus");
    }
  }

  if (!wifiOk) {
    if (now - g_iotTWifi >= IOT_WIFI_RETRY_MS) {
      g_iotTWifi = now;
      WiFi.disconnect();
      WiFi.begin(IOT_WIFI_SSID, IOT_WIFI_PASS);
    }
    return;
  }

  if (!g_iotMqtt.connected()) {
    if (now - g_iotTMqtt >= IOT_MQTT_RETRY_MS) {
      bool waktuSiap = (time(nullptr) > 1700000000L) || (now - g_iotTWifiUp > 20000);   // tunggu NTP maks 20 dtk
      if (waktuSiap) {
        g_iotTMqtt = now;
        iotSambungMqtt();
      }
    }
    return;
  }

  g_iotMqtt.loop();                              // keepalive + paket masuk

  if (data.ms != 0 && now - g_iotTPub >= IOT_TELEMETRI_MS) {   // data.ms == 0: data bersama belum terisi
    g_iotTPub = now;
    iotKirimTelemetri(data);
  }
#else
  (void)data;
#endif
}