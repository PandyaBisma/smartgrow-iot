// =============================================================================
//  hal_esp32.h  -  perangkat keras sebenarnya (ESP32 DevKit V4, core Arduino-ESP32 3.x)
//
//  Library yang dibutuhkan (Library Manager):
//    - "DHT sensor library"  oleh Adafruit  (+ "Adafruit Unified Sensor")
//    - "Adafruit ADS1X15"    oleh Adafruit
//    - "LiquidCrystal I2C"   oleh Frank de Brabander
//  PCF8574, PWM, HC-SR04, ADC tanah, dan encoder memakai Wire/fungsi bawaan (tanpa library).
// =============================================================================
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_ADS1X15.h>
#include <LiquidCrystal_I2C.h>
#include <driver/gpio.h>
#include "konfigurasi.h"

static DHT                 s_dht1(PIN_DHT[0], DHT22);
static DHT                 s_dht2(PIN_DHT[1], DHT22);
static Adafruit_ADS1115    s_ads;
static LiquidCrystal_I2C   s_lcd(ALAMAT_LCD, 20, 4);
static uint8_t             s_pcf = 0xFF;          // 1 = relai OFF (aktif LOW)
static bool                s_adsAda = false;

static inline uint32_t halMillis() { return millis(); }

// true hanya bila PCF8574 men-ACK byte yang dikirim (ACK = perintah DITERIMA; bukan jaminan relai benar-benar berpindah)
static bool pcfTulis() {
  for (uint8_t coba = 0; coba < 2; coba++) {
    Wire.beginTransmission(ALAMAT_PCF);
    Wire.write(s_pcf);
    if (Wire.endTransmission() == 0) return true;
  }
  return false;
}

// maskOn: bit (k-1) = 1 -> pompa k ON (relai aktif LOW, jadi bit dibalik). Bit 6-7 PCF tidak dipakai (selalu 1).
static bool halRelayMask(uint8_t maskOn) {
  s_pcf = (uint8_t)(0xFF & ~(maskOn & 0x3F));
  return pcfTulis();
}

static void halKipasPwm(uint8_t kanal, uint8_t pwm) {
  if (kanal > 1) return;
  ledcWrite(PIN_KIPAS[kanal], pwm);
}

// -----------------------------------------------------------------------------------------------
//  Pembacaan DHT22 tanpa library Adafruit (SG-1.3-dht).
//  Alasan: loop 80 pulsa pada library Adafruit tidak keluar dini saat TIMEOUT, sedangkan batas waktunya
//  dihitung dalam putaran digitalRead (bukan mikrodetik). Pada jalur data yang terganggu, interupsi bisa
//  mati > 300 ms dan ESP32 restart (Interrupt wdt timeout on CPU1). Versi ini:
//    - batas waktu berbasis siklus CPU (mikrodetik nyata),
//    - keluar pada TIMEOUT pertama,
//    - interupsi mati hanya selama pembacaan 40 bit (normal ~5 ms, terburuk ~6 ms).
// -----------------------------------------------------------------------------------------------
static portMUX_TYPE s_dhtMux = portMUX_INITIALIZER_UNLOCKED;

// Menunggu sampai pin BERUBAH dari 'level'. Mengembalikan lama (mikrodetik), atau -1 bila melewati batasUs.
static inline int32_t dhtTunggu(gpio_num_t g, int level, uint32_t batasUs, uint32_t siklusPerUs) {
  const uint32_t t0 = ESP.getCycleCount();
  const uint32_t batas = batasUs * siklusPerUs;
  while (gpio_get_level(g) == level) {
    if ((uint32_t)(ESP.getCycleCount() - t0) > batas) return -1;
  }
  return (int32_t)((uint32_t)(ESP.getCycleCount() - t0) / siklusPerUs);
}

static bool halBacaDHT(uint8_t idx, float& t, float& rh) {
  const uint8_t pin = PIN_DHT[idx ? 1 : 0];
  const gpio_num_t g = (gpio_num_t)pin;
  const uint32_t siklusPerUs = getCpuFrequencyMhz();
  uint8_t d[5] = {0, 0, 0, 0, 0};

  pinMode(pin, INPUT_PULLUP);
  delay(1);                                   // beri waktu jalur naik lewat pull-up
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delayMicroseconds(1100);                    // sinyal mulai DHT22: LOW >= 1 ms
  pinMode(pin, INPUT_PULLUP);                 // lepas jalur; sensor membalas
  delayMicroseconds(55);                      // seperti library Adafruit: sensor sudah menarik jalur ke LOW

  bool ok = true;
  portENTER_CRITICAL(&s_dhtMux);              // bagian kritis waktu: hanya selama pembacaan bit
  if (dhtTunggu(g, 0, 120, siklusPerUs) < 0) ok = false;          // sisa LOW balasan sensor (total ~80 us)
  else if (dhtTunggu(g, 1, 120, siklusPerUs) < 0) ok = false;     // HIGH balasan sensor (~80 us)
  else {
    for (uint8_t i = 0; i < 40; i++) {
      const int32_t lo = dhtTunggu(g, 0, 100, siklusPerUs);       // LOW ~50 us
      if (lo < 0) { ok = false; break; }
      const int32_t hi = dhtTunggu(g, 1, 100, siklusPerUs);       // HIGH ~26 us (bit 0) atau ~70 us (bit 1)
      if (hi < 0) { ok = false; break; }
      d[i >> 3] = (uint8_t)(d[i >> 3] << 1);
      if (hi > lo) d[i >> 3] |= 1;
    }
  }
  portEXIT_CRITICAL(&s_dhtMux);

  if (!ok) return false;
  if ((uint8_t)(d[0] + d[1] + d[2] + d[3]) != d[4]) return false;  // checksum salah
  rh = (float)(((uint16_t)d[0] << 8) | d[1]) * 0.1f;
  float c = (float)(((uint16_t)(d[2] & 0x7F) << 8) | d[3]) * 0.1f;
  if (d[2] & 0x80) c = -c;
  t = c;
  return true;
}

static uint16_t halBacaSoilRaw(uint8_t idx) {
  return (uint16_t)analogRead(PIN_SOIL[idx % 3]);
}

static bool halBacaADS(uint8_t kanal, int16_t& raw) {
  if (!s_adsAda) return false;
  Wire.beginTransmission(ALAMAT_ADS);                         // library Adafruit tidak melaporkan kegagalan I2C: periksa ACK dulu
  if (Wire.endTransmission() != 0) return false;
  raw = s_ads.readADC_SingleEnded(kanal);
  return true;
}

static bool halBacaJarakCm(float& cm) {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(3);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long us = pulseIn(PIN_ECHO, HIGH, 30000UL);
  if (us == 0) return false;
  cm = (float)((double)us * KECEPATAN_SUARA_CM_US / 2.0);
  return true;
}

static void halLcdTulis(uint8_t baris, const char* t) {
  s_lcd.setCursor(0, baris);
  s_lcd.print(t);
}

// KY-040: dekode kuadratur lewat interrupt pada CLK dan DT (tidak kehilangan langkah saat loop tertahan
// pembacaan DHT/ADS/HC-SR04). Transisi tidak sah (pantulan kontak) bernilai 0 pada tabel.
static portMUX_TYPE     s_encMux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint8_t s_encLama = 3;
static volatile int8_t  s_encAcc = 0;
static volatile int16_t s_encLangkah = 0;
static void IRAM_ATTR isrEncoder() {
  static const int8_t tabel[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
  uint8_t s = (uint8_t)((gpio_get_level((gpio_num_t)PIN_ENC_CLK) << 1) | gpio_get_level((gpio_num_t)PIN_ENC_DT));
  portENTER_CRITICAL_ISR(&s_encMux);
  s_encAcc = (int8_t)(s_encAcc + tabel[(s_encLama << 2) | s]);
  s_encLama = s;
  if (s_encAcc >= ENCODER_TRANSISI_PER_KLIK)  { s_encAcc = 0; if (s_encLangkah < 20)  s_encLangkah++; }
  if (s_encAcc <= -ENCODER_TRANSISI_PER_KLIK) { s_encAcc = 0; if (s_encLangkah > -20) s_encLangkah--; }
  portEXIT_CRITICAL_ISR(&s_encMux);
}
static int halEncoderGerak() {
  int hasil = 0;
  portENTER_CRITICAL(&s_encMux);
  if (s_encLangkah > 0) { s_encLangkah--; hasil = 1; } else if (s_encLangkah < 0) { s_encLangkah++; hasil = -1; }
  portEXIT_CRITICAL(&s_encMux);
  if (ENCODER_BALIK_ARAH) hasil = -hasil;
  return hasil;
}

static bool halTombolTekan() { return digitalRead(PIN_ENC_SW) == LOW; }

static void halInit() {
  // 1) aktuator dulu: seluruh relai OFF dan PWM kipas 0 sebelum yang lain
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(I2C_CLOCK_HZ);
  halRelayMask(0);                                  // hasilnya diperiksa ulang oleh aktInit()
  for (uint8_t k = 0; k < 2; k++) { ledcAttach(PIN_KIPAS[k], FREK_PWM_HZ, 8); ledcWrite(PIN_KIPAS[k], 0); }
  // 2) sensor
  pinMode(PIN_TRIG, OUTPUT); digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_ECHO, INPUT);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  s_dht1.begin(); s_dht2.begin();
  s_adsAda = s_ads.begin(ALAMAT_ADS);
  if (s_adsAda) { s_ads.setGain(GAIN_ONE); s_ads.setDataRate(RATE_ADS1115_128SPS); }
  // 3) antarmuka lokal
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  s_encLama = (uint8_t)((digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT));
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), isrEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), isrEncoder, CHANGE);
  s_lcd.init();
  s_lcd.backlight();
  Wire.setClock(I2C_CLOCK_HZ);                      // library LCD/ADS dapat memanggil Wire.begin() ulang
}
