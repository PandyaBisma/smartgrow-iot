// =============================================================================
//  menu.h  -  layar LCD 20x4 dan menu encoder KY-040 (non-blocking)
//
//  Beranda  : putar atau tekan -> masuk menu.
//  Menu     : putar = pilih, tekan = jalankan, tekan lama = kembali ke beranda.
//  Menu: Mode | Pompa manual | Kipas manual | Uji relai | Reset refill | Reset dosing | Kembali
//  Pompa manual / kipas manual / uji relai hanya aktif pada mode MANUAL.
// =============================================================================
#pragma once
#include <string.h>

enum Layar : uint8_t { LY_BERANDA = 0, LY_MENU, LY_POMPA, LY_KIPAS, LY_UJI };

struct MenuState {
  Layar    layar; uint8_t kursor; uint32_t sentuhTerakhir;
  char     pesan[21]; uint32_t pesanSampai; bool adaPesan;
  // tombol
  bool     tekanLama, tekan; uint32_t tTekan; bool sudahPanjang;
  // LCD
  char     cache[4][21]; uint8_t barisBerikut; uint32_t tLcd;
  MenuState() : layar(LY_BERANDA), kursor(0), sentuhTerakhir(0), pesanSampai(0), adaPesan(false),
                tekanLama(false), tekan(false), tTekan(0), sudahPanjang(false), barisBerikut(0), tLcd(0) {
    pesan[0] = 0;
    for (uint8_t i = 0; i < 4; i++) { for (uint8_t j = 0; j < 20; j++) cache[i][j] = '\x01'; cache[i][20] = 0; }
  }
};
static MenuState g_m;

static const uint8_t N_MENU = 7;

static void menuPesan(const char* t, uint32_t now) {
  strncpy(g_m.pesan, t, 20); g_m.pesan[20] = 0;
  g_m.pesanSampai = now + 2000; g_m.adaPesan = true;
}

// ---- format angka (NaN -> "--")
static const char* fn(double x, uint8_t desimal, char* buf, size_t n) {
  if (isnan(x)) { snprintf(buf, n, "--"); return buf; }
  snprintf(buf, n, "%.*f", desimal, x);
  return buf;
}

static void lcdBaris(uint8_t b, const char* teks, uint32_t now) {   // simpan ke cache; kirim di menuLcdKirim
  (void)now;
  char t[21];
  size_t n = strlen(teks); if (n > 20) n = 20;
  memcpy(t, teks, n);
  for (size_t i = n; i < 20; i++) t[i] = ' ';
  t[20] = 0;
  if (strcmp(t, g_m.cache[b]) != 0) { strcpy(g_m.cache[b], t); g_m.cache[b][20] = 0; }
}

static void menuGambar(uint32_t now) {
  char l[48], a[12], b[12], c[12], d[12];
  const Sensor& s = g_sensor;
  if (g_m.layar == LY_BERANDA) {
    snprintf(l, sizeof(l), "T%s RH%s %s", fn(s.suhuRata, 1, a, 12), fn(s.rhRata, 0, b, 12), g_k.mode ? "MAN" : "OTO");
    lcdBaris(0, l, now);
    snprintf(l, sizeof(l), "Tnh%s %s %s%%", fn(s.soil[0], 0, a, 12), fn(s.soil[1], 0, b, 12), fn(s.soil[2], 0, c, 12));
    lcdBaris(1, l, now);
    bool adsV = sensorValid(SN_ADS), hcV = sensorValid(SN_HC);                    // sensor gagal: tampilkan "--", bukan nilai basi
    snprintf(l, sizeof(l), "TDS%s pH%s L%s%%", adsV ? fn(s.tds, 0, a, 12) : "--", adsV ? fn(g_k.phLogika, 1, b, 12) : "--", hcV ? fn(s.level, 0, c, 12) : "--");
    lcdBaris(2, l, now);
    if (g_m.adaPesan) lcdBaris(3, g_m.pesan, now);
    else {
      const char* pr = "IDLE";
      char x[16];
      if (!g_akt.relaiOk) pr = "RELAI ERR!";
      else if (g_k.dTahan) pr = "DOS TAHAN";
      else if (g_k.proses == PR_IRIGASI) { snprintf(x, sizeof(x), "IRIG P%u", g_k.irPompa); pr = x; }
      else if (g_k.proses == PR_REFILL) pr = "REFILL";
      else if (g_k.proses == PR_DOSING) pr = "DOSING";
      else if (g_k.ujiAktif) { snprintf(x, sizeof(x), "UJI P%u", g_k.ujiIdx); pr = x; }
      snprintf(l, sizeof(l), "%s K%s%%%s%s", pr, fn(g_k.duty, 0, d, 12), g_k.rfGagal ? " !R" : "", g_k.dosingGagal ? " !D" : "");
      lcdBaris(3, l, now);
    }
    return;
  }
  if (g_m.layar == LY_MENU) {
    static const char* nama[N_MENU] = {"Mode", "Pompa manual", "Kipas manual", "Uji relai", "Reset refill", "Reset dosing", "Kembali"};
    uint8_t awal = g_m.kursor < 3 ? 0 : (g_m.kursor > N_MENU - 2 ? N_MENU - 4 : g_m.kursor - 2);
    for (uint8_t i = 0; i < 4; i++) {
      uint8_t idx = (uint8_t)(awal + i);
      if (idx == 0) snprintf(l, sizeof(l), "%cMode: %s", g_m.kursor == idx ? '>' : ' ', g_k.mode ? "MANUAL" : "OTOMATIS");
      else snprintf(l, sizeof(l), "%c%s", g_m.kursor == idx ? '>' : ' ', nama[idx]);
      lcdBaris(i, l, now);
    }
    return;
  }
  if (g_m.layar == LY_POMPA) {
    uint8_t awal = g_m.kursor < 3 ? 0 : (g_m.kursor > 4 ? 4 : g_m.kursor - 2);
    for (uint8_t i = 0; i < 4; i++) {
      uint8_t idx = (uint8_t)(awal + i);
      if (idx < 6) {
        uint8_t k = (uint8_t)(idx + 1);
        if (!g_akt.relaiOk) snprintf(l, sizeof(l), "%cP%u ? (relai ERR)", g_m.kursor == idx ? '>' : ' ', k);
        else if (g_akt.aktif(k)) snprintf(l, sizeof(l), "%cP%u ON %lus", g_m.kursor == idx ? '>' : ' ', k, (unsigned long)((now - g_akt.onSejak[k - 1]) / 1000));
        else snprintf(l, sizeof(l), "%cP%u OFF", g_m.kursor == idx ? '>' : ' ', k);
      } else snprintf(l, sizeof(l), "%cKembali", g_m.kursor == idx ? '>' : ' ');
      lcdBaris(i, l, now);
    }
    return;
  }
  if (g_m.layar == LY_KIPAS) {
    lcdBaris(0, "KIPAS MANUAL", now);
    snprintf(l, sizeof(l), "Duty: %u%%", g_k.kipasManualPersen); lcdBaris(1, l, now);
    snprintf(l, sizeof(l), "PWM : %u/255", g_k.pwm); lcdBaris(2, l, now);
    lcdBaris(3, "Putar=ubah Tahan=back", now);
    return;
  }
  // LY_UJI
  lcdBaris(0, "UJI RELAI", now);
  snprintf(l, sizeof(l), "Pompa P%u ON", g_k.ujiIdx); lcdBaris(1, l, now);
  lcdBaris(2, g_k.ujiAktif ? "Berjalan..." : "Selesai", now);
  lcdBaris(3, "Tahan = batal/keluar", now);
}

static void menuLcdKirim(uint32_t now) {                      // satu baris per PERIODE_LCD_MS
  if (kontrolTundaSensor()) return;                           // selama pulsa dosing: bus I2C (100 kHz) tidak dipakai LCD, supaya lebar pulsa tidak meleset
  if (!lewat(now, g_m.tLcd, PERIODE_LCD_MS)) return;
  g_m.tLcd = now;
  for (uint8_t i = 0; i < 4; i++) {
    uint8_t b = (uint8_t)((g_m.barisBerikut + i) % 4);
    static char terkirim[4][21];
    static bool awal = true;
    if (awal) { for (uint8_t r = 0; r < 4; r++) terkirim[r][0] = 0; awal = false; }
    if (strcmp(terkirim[b], g_m.cache[b]) != 0) {
      halLcdTulis(b, g_m.cache[b]);
      strcpy(terkirim[b], g_m.cache[b]);
      g_m.barisBerikut = (uint8_t)((b + 1) % 4);
      return;
    }
  }
}

// ---- tombol: 1 = tekan singkat, 2 = tekan lama (sekali per penekanan), 0 = tidak ada
static uint8_t menuTombol(uint32_t now) {
  bool t = halTombolTekan();
  uint8_t ev = 0;
  if (t && !g_m.tekan) { if (lewat(now, g_m.tTekan, TOMBOL_DEBOUNCE_MS)) { g_m.tekan = true; g_m.tTekan = now; g_m.sudahPanjang = false; } }
  else if (t && g_m.tekan) {
    if (!g_m.sudahPanjang && lewat(now, g_m.tTekan, TOMBOL_TAHAN_MS)) { g_m.sudahPanjang = true; ev = 2; }
  } else if (!t && g_m.tekan) {
    if (lewat(now, g_m.tTekan, TOMBOL_DEBOUNCE_MS)) { g_m.tekan = false; g_m.tTekan = now; if (!g_m.sudahPanjang) ev = 1; }
  } else if (!t) { g_m.tTekan = now; }                          // acuan debounce saat lepas
  return ev;
}

static void menuPilih(uint32_t now) {
  switch (g_m.layar) {
    case LY_MENU:
      switch (g_m.kursor) {
        case 0: kontrolSetMode(g_k.mode ? 0 : 1, now); break;
        case 1: if (g_k.mode) { g_m.layar = LY_POMPA; g_m.kursor = 0; } else menuPesan("Pilih mode MANUAL", now); break;
        case 2: if (g_k.mode) { g_m.layar = LY_KIPAS; } else menuPesan("Pilih mode MANUAL", now); break;
        case 3: if (g_k.mode) { kontrolMulaiUji(now); g_m.layar = LY_UJI; } else menuPesan("Pilih mode MANUAL", now); break;
        case 4: kontrolResetRefill(); menuPesan("Refill di-reset", now); break;
        case 5: kontrolResetDosing(); menuPesan("Dosing di-reset", now); break;
        default: g_m.layar = LY_BERANDA; break;
      }
      break;
    case LY_POMPA:
      if (g_m.kursor < 6) {
        uint8_t k = (uint8_t)(g_m.kursor + 1);
        if (!kontrolManualPompa(k, !g_akt.aktif(k), now)) menuPesan(g_akt.relaiOk ? "Ditolak (interlock)" : "Relai ERR (I2C)", now);
      } else g_m.layar = LY_MENU;
      break;
    case LY_KIPAS: g_m.layar = LY_MENU; break;
    default: break;
  }
}

static void menuKembali(uint32_t now) {
  if (g_k.ujiAktif) { kontrolBatalUji(now); if (g_m.layar == LY_UJI) { g_m.layar = LY_MENU; return; } }
  switch (g_m.layar) {
    case LY_BERANDA: break;
    case LY_UJI: kontrolBatalUji(now); g_m.layar = LY_MENU; break;
    case LY_MENU: g_m.layar = LY_BERANDA; break;
    default: g_m.layar = LY_MENU; g_m.kursor = 0; break;
  }
}

static void menuUpdate(uint32_t now) {
  int e = halEncoderGerak();
  uint8_t tb = menuTombol(now);
  if (e || tb) { g_m.sentuhTerakhir = now; if (g_k.mode == 1) g_k.aktivitasT = now; }
  if (g_m.adaPesan && !belumSampai(now, g_m.pesanSampai)) g_m.adaPesan = false;

  if (tb == 2) menuKembali(now);
  else if (g_m.layar == LY_BERANDA) { if (e || tb == 1) { g_m.layar = LY_MENU; g_m.kursor = 0; } }
  else {
    if (e) {
      if (g_m.layar == LY_MENU) { int k = (int)g_m.kursor + e; g_m.kursor = (uint8_t)(k < 0 ? 0 : (k >= N_MENU ? N_MENU - 1 : k)); }
      else if (g_m.layar == LY_POMPA) { int k = (int)g_m.kursor + e; g_m.kursor = (uint8_t)(k < 0 ? 0 : (k > 6 ? 6 : k)); }
      else if (g_m.layar == LY_KIPAS) { int p = (int)g_k.kipasManualPersen + 10 * e; p = p < 0 ? 0 : (p > 100 ? 100 : p); kontrolManualKipas((uint8_t)p, now); }
    }
    if (tb == 1) menuPilih(now);
  }
  if (g_m.layar == LY_UJI && !g_k.ujiAktif && g_k.mode == 0) g_m.layar = LY_MENU;
  if (g_m.layar != LY_BERANDA && lewat(now, g_m.sentuhTerakhir, MENU_TIMEOUT_MS)) {
    if (g_m.layar == LY_UJI) kontrolBatalUji(now);
    g_m.layar = LY_BERANDA;
  }
  menuGambar(now);
  menuLcdKirim(now);
}
