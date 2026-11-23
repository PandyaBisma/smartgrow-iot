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

static bool halBacaDHT(uint8_t idx, float& t, float& rh) {
  DHT& d = (idx == 0) ? s_dht1 : s_dht2;
  float h = d.readHumidity();
  float c = d.readTemperature();
  if (isnan(h) || isnan(c)) return false;
  t = c; rh = h;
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
