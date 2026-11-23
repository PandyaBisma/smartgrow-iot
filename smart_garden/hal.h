// =============================================================================
//  hal.h  -  lapisan perangkat keras (Hardware Abstraction Layer)
//
//  Seluruh logika kendali hanya memanggil fungsi-fungsi di bawah ini. Di ESP32 diisi oleh
//  hal_esp32.h; di simulasi Linux (uji logika) diisi oleh hal_sim.h (-DSIMULASI).
//
//    uint32_t halMillis();
//    void     halInit();                                   // relai OFF, PWM 0, init perangkat
//    bool     halBacaDHT(uint8_t idx, float& t, float& rh);// idx 0/1; false bila gagal
//    uint16_t halBacaSoilRaw(uint8_t idx);                 // ADC 12 bit, idx 0..2
//    bool     halBacaADS(uint8_t kanal, int16_t& raw);     // 0 = TDS, 1 = pH
//    bool     halBacaJarakCm(float& cm);                   // false bila tidak ada pantulan
//    bool     halRelayMask(uint8_t maskOn);                // bit (k-1)=1 -> pompa k ON; true hanya bila PCF8574 men-ACK
//    void     halKipasPwm(uint8_t kanal, uint8_t pwm);     // kanal 0/1
//    void     halLcdTulis(uint8_t baris, const char* t);   // t = tepat 20 karakter
//    int      halEncoderGerak();                           // -1, 0, +1 (satu langkah, dikonsumsi)
//    bool     halTombolTekan();                            // true selama tombol ditekan
// =============================================================================
#pragma once
#ifdef SIMULASI
  #include "hal_sim.h"
#else
  #include "hal_esp32.h"
#endif
