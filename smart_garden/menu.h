// =============================================================================
//  menu.h  -  layar LCD 20x4 dan menu encoder KY-040 (non-blocking)
//
//  Beranda  : Putar knob = ganti halaman monitor (Dashboard, Iklim, Tanah, Tandon, Pompa)
//             Tekan (klik) = masuk ke Menu Pengaturan
//             Tekan lama = kembali ke Dashboard utama (Halaman 0)
//  Menu     : Putar knob = pilih menu (kursor '>')
//             Tekan (klik) = jalankan / masuk sub-menu
//             Tekan lama = kembali ke Beranda
//  Sub-menu : Kontrol Pompa P1-P6 | Atur Kipas PWM | Uji Relai Auto | Reset Refill/Dosing
// =============================================================================
#pragma once
#include <string.h>

enum Layar : uint8_t { LY_BERANDA = 0, LY_MENU, LY_POMPA, LY_KIPAS, LY_UJI };

static const uint8_t N_HAL_BERANDA = 5;
static const uint8_t N_MENU = 7;

struct MenuState {
  Layar    layar;
  uint8_t  kursor;
  uint8_t  halBeranda;
  uint32_t sentuhTerakhir;
  char     pesan[21];
  uint32_t pesanSampai;
  bool     adaPesan;
  // tombol
  bool     tekanLama, tekan;
  uint32_t tTekan;
  bool     sudahPanjang;
  // LCD cache
  char     cache[4][21];
  uint8_t  barisBerikut;
  uint32_t tLcd;

  MenuState() : layar(LY_BERANDA), kursor(0), halBeranda(0), sentuhTerakhir(0),
                pesanSampai(0), adaPesan(false), tekanLama(false), tekan(false),
                tTekan(0), sudahPanjang(false), barisBerikut(0), tLcd(0) {
    pesan[0] = 0;
    for (uint8_t i = 0; i < 4; i++) {
      for (uint8_t j = 0; j < 20; j++) cache[i][j] = '\x01';
      cache[i][20] = 0;
    }
  }
};
static MenuState g_m;

static void menuPesan(const char* t, uint32_t now) {
  strncpy(g_m.pesan, t, 20);
  g_m.pesan[20] = 0;
  g_m.pesanSampai = now + 1800; // Tampilkan pop-up selama 1.8 detik
  g_m.adaPesan = true;
}

// ---- format angka (NaN -> "--")
static const char* fn(double x, uint8_t desimal, char* buf, size_t n) {
  if (isnan(x)) { snprintf(buf, n, "--"); return buf; }
  snprintf(buf, n, "%.*f", desimal, x);
  return buf;
}

static void lcdBaris(uint8_t b, const char* teks, uint32_t now) {
  (void)now;
  char t[21];
  size_t n = strlen(teks);
  if (n > 20) n = 20;
  memcpy(t, teks, n);
  for (size_t i = n; i < 20; i++) t[i] = ' ';
  t[20] = 0;
  if (strcmp(t, g_m.cache[b]) != 0) {
    strcpy(g_m.cache[b], t);
    g_m.cache[b][20] = 0;
  }
}

static void menuGambar(uint32_t now) {
  char l[48], a[12], b[12], c[12], d[12];
  const Sensor& s = g_sensor;

  // 0. POP-UP NOTIFIKASI SEMENTARA (TAMPIL DI ATAS SEMUA LAYAR)
  if (g_m.adaPesan) {
    lcdBaris(0, "====================", now);
    lcdBaris(1, "   ! INFORMASI !    ", now);
    snprintf(l, sizeof(l), " %-18s ", g_m.pesan);
    lcdBaris(2, l, now);
    lcdBaris(3, "====================", now);
    return;
  }

  // 1. HALAMAN BERANDA (MONITOR MULTI-PAGE)
  if (g_m.layar == LY_BERANDA) {
    bool adsV = sensorAdsValid();
    bool hcV  = sensorLevelValid();

    switch (g_m.halBeranda) {
      // -------------------------------------------------------------
      // Hal 0: DASHBOARD UTAMA (Ringkasan Lengkap Parameter)
      // -------------------------------------------------------------
      case 0: {
        // Baris 0: [MAN]/[OTO] + Status Proses + Kipas Duty + Peringatan
        const char* pr = "IDLE";
        if (!g_akt.relaiOk) pr = "RELAI!";
        else if (g_k.dTahan) pr = "DOS-THN";
        else if (g_k.ujiAktif) { snprintf(d, sizeof(d), "UJI P%u", g_k.ujiIdx); pr = d; }
        else if (g_k.proses == PR_IRIGASI) { snprintf(d, sizeof(d), "IRIG P%u", g_k.irPompa); pr = d; }
        else if (g_k.proses == PR_REFILL) pr = "REFILL";
        else if (g_k.proses == PR_DOSING) pr = "DOSING";

        char warn[5] = "";
        if (g_k.rfGagal && g_k.dosingGagal) strcpy(warn, "!RD");
        else if (g_k.rfGagal) strcpy(warn, "!R");
        else if (g_k.dosingGagal) strcpy(warn, "!D");

        char dutyBuf[10];
        snprintf(dutyBuf, sizeof(dutyBuf), " K%.0f%%%s", g_k.duty, warn);
        uint8_t sisa = (uint8_t)(20 - 5 - 1 - strlen(dutyBuf));
        snprintf(l, sizeof(l), "%s %-*.*s%s", g_k.mode ? "[MAN]" : "[OTO]", sisa, sisa, pr, dutyBuf);
        lcdBaris(0, l, now);

        // Baris 1: Suhu & RH
        snprintf(l, sizeof(l), "Suhu:%4s\xDFC  RH:%2s%% ", fn(s.suhuRata, 1, a, sizeof(a)), fn(s.rhRata, 0, b, sizeof(b)));
        lcdBaris(1, l, now);

        // Baris 2: Kelembapan Tanah 3 Tingkat
        snprintf(l, sizeof(l), "Tanah: %2s%%  %2s%%  %2s%%", fn(s.soil[0], 0, a, sizeof(a)), fn(s.soil[1], 0, b, sizeof(b)), fn(s.soil[2], 0, c, sizeof(c)));
        lcdBaris(2, l, now);

        // Baris 3: Tandon Nutrisi (Level Air, TDS, pH)
        const char* sTds = adsV ? fn(s.tds, 0, a, sizeof(a)) : "---";
        const char* sPh  = adsV ? fn(g_k.phLogika, 1, b, sizeof(b)) : "-.-";
        const char* sLvl = hcV  ? fn(s.level, 0, c, sizeof(c)) : "--";
        snprintf(l, sizeof(l), "TDS:%3s pH:%3s L:%2s%%", sTds, sPh, sLvl);
        lcdBaris(3, l, now);
        break;
      }

      // -------------------------------------------------------------
      // Hal 1: IKLIM & KIPAS (DHT22 & MOSFET PWM)
      // -------------------------------------------------------------
      case 1: {
        lcdBaris(0, "-- IKLIM & KIPAS ---", now);
        snprintf(l, sizeof(l), "Suhu Udara : %4s \xDFC", fn(s.suhuRata, 1, a, sizeof(a)));
        lcdBaris(1, l, now);
        snprintf(l, sizeof(l), "Kelembapan : %2s %% RH", fn(s.rhRata, 0, b, sizeof(b)));
        lcdBaris(2, l, now);
        snprintf(l, sizeof(l), "Kipas Angin: %2.0f %%   ", g_k.duty);
        lcdBaris(3, l, now);
        break;
      }

      // -------------------------------------------------------------
      // Hal 2: MEDIA TANAH (3 TINGKAT VERTICAL GARDEN)
      // -------------------------------------------------------------
      case 2: {
        lcdBaris(0, "-- KELEMBAPAN TANAH ", now);
        snprintf(l, sizeof(l), "T1 (Atas)   : %2s %%  ", fn(s.soil[0], 0, a, sizeof(a)));
        lcdBaris(1, l, now);
        snprintf(l, sizeof(l), "T2 (Tengah) : %2s %%  ", fn(s.soil[1], 0, b, sizeof(b)));
        lcdBaris(2, l, now);
        snprintf(l, sizeof(l), "T3: %2s%%   Rata: %2s%%", fn(s.soil[2], 0, a, sizeof(a)), fn(s.soilRata, 0, b, sizeof(b)));
        lcdBaris(3, l, now);
        break;
      }

      // -------------------------------------------------------------
      // Hal 3: TANDON & NUTRISI (ADS1115 & HC-SR04)
      // -------------------------------------------------------------
      case 3: {
        lcdBaris(0, "- TANDON & NUTRISI -", now);
        snprintf(l, sizeof(l), "Level Air  : %3s %%  ", hcV ? fn(s.level, 0, a, sizeof(a)) : "--");
        lcdBaris(1, l, now);
        snprintf(l, sizeof(l), "TDS Nutrisi: %3s ppm", adsV ? fn(s.tds, 0, b, sizeof(b)) : "---");
        lcdBaris(2, l, now);
        snprintf(l, sizeof(l), "pH Larutan : %4s   ", adsV ? fn(g_k.phLogika, 2, c, sizeof(c)) : "--.-");
        lcdBaris(3, l, now);
        break;
      }

      // -------------------------------------------------------------
      // Hal 4: STATUS POMPA RELAI (P1..P6)
      // -------------------------------------------------------------
      case 4: {
        lcdBaris(0, "-- STATUS POMPA ----", now);
        snprintf(l, sizeof(l), "P1:%s P2:%s P3:%s",
                 g_akt.aktif(1) ? "ON " : "OFF",
                 g_akt.aktif(2) ? "ON " : "OFF",
                 g_akt.aktif(3) ? "ON " : "OFF");
        lcdBaris(1, l, now);
        snprintf(l, sizeof(l), "P4:%s P5:%s P6:%s",
                 g_akt.aktif(4) ? "ON " : "OFF",
                 g_akt.aktif(5) ? "ON " : "OFF",
                 g_akt.aktif(6) ? "ON " : "OFF");
        lcdBaris(2, l, now);
        snprintf(l, sizeof(l), "Relai:%s | Mode:%s", g_akt.relaiOk ? "OK " : "ERR", g_k.mode ? "MAN" : "OTO");
        lcdBaris(3, l, now);
        break;
      }
    }
    return;
  }

  // 2. MENU UTAMA (LY_MENU)
  if (g_m.layar == LY_MENU) {
    static const char* const menuNama[N_MENU] = {
      "Mode Sistem",
      "Kontrol Pompa",
      "Atur Kipas Angin",
      "Uji Relai Auto",
      "Reset Refill",
      "Reset Dosing",
      "< Kembali"
    };

    snprintf(l, sizeof(l), "MENU UTAMA     (%u/%u)", g_m.kursor + 1, N_MENU);
    lcdBaris(0, l, now);

    uint8_t awal = 0;
    if (g_m.kursor >= 2) awal = g_m.kursor - 1;
    if (awal > N_MENU - 3) awal = N_MENU - 3;

    for (uint8_t i = 0; i < 3; i++) {
      uint8_t idx = (uint8_t)(awal + i);
      char cur = (g_m.kursor == idx) ? '>' : ' ';
      if (idx == 0) {
        snprintf(l, sizeof(l), "%c1.Mode: [%s]", cur, g_k.mode ? "MANUAL" : "OTOMAT");
      } else {
        snprintf(l, sizeof(l), "%c%u.%s", cur, idx + 1, menuNama[idx]);
      }
      lcdBaris(i + 1, l, now);
    }
    return;
  }

  // 3. SUBMENU POMPA MANUAL (LY_POMPA)
  if (g_m.layar == LY_POMPA) {
    static const char* const pompaNama[6] = {
      "P1:IrigAir",
      "P2:IrigNut",
      "P3:Refill ",
      "P4:Mixer  ",
      "P5:Dosis A",
      "P6:Dosis B"
    };

    snprintf(l, sizeof(l), "KONTROL POMPA  (%u/7)", g_m.kursor + 1);
    lcdBaris(0, l, now);

    uint8_t awal = 0;
    if (g_m.kursor >= 2) awal = g_m.kursor - 1;
    if (awal > 4) awal = 4;

    for (uint8_t i = 0; i < 3; i++) {
      uint8_t idx = (uint8_t)(awal + i);
      char cur = (g_m.kursor == idx) ? '>' : ' ';
      if (idx < 6) {
        uint8_t k = (uint8_t)(idx + 1);
        if (!g_akt.relaiOk) {
          snprintf(l, sizeof(l), "%c%s  [ERR!]", cur, pompaNama[idx]);
        } else if (g_akt.aktif(k)) {
          unsigned long sOn = (unsigned long)((now - g_akt.onSejak[k - 1]) / 1000);
          snprintf(l, sizeof(l), "%c%s [ON%3lus]", cur, pompaNama[idx], sOn);
        } else {
          snprintf(l, sizeof(l), "%c%s  [OFF]", cur, pompaNama[idx]);
        }
      } else {
        snprintf(l, sizeof(l), "%c< Kembali", cur);
      }
      lcdBaris(i + 1, l, now);
    }
    return;
  }

  // 4. SUBMENU KIPAS MANUAL (LY_KIPAS)
  if (g_m.layar == LY_KIPAS) {
    lcdBaris(0, "=== ATUR KIPAS ===  ", now);
    snprintf(l, sizeof(l), "Kecepatan : %3u %%   ", g_k.kipasManualPersen);
    lcdBaris(1, l, now);

    // Visual progress bar 10 karakter: [==========]
    char bar[13];
    bar[0] = '[';
    uint8_t isi = (g_k.kipasManualPersen + 5) / 10;
    if (isi > 10) isi = 10;
    for (uint8_t b = 0; b < 10; b++) bar[b + 1] = (b < isi) ? '=' : '-';
    bar[11] = ']';
    bar[12] = 0;

    snprintf(l, sizeof(l), "%s PWM:%3u", bar, g_k.pwm);
    lcdBaris(2, l, now);
    lcdBaris(3, "Putar:Ubah Klik:OK  ", now);
    return;
  }

  // 5. SUBMENU UJI RELAI (LY_UJI)
  if (g_m.layar == LY_UJI) {
    static const char* const ujiNama[6] = {
      "P1 Irigasi Air",
      "P2 Irigasi Nutrisi",
      "P3 Refill Air",
      "P4 Mixer Pengaduk",
      "P5 Dosing Nutrisi A",
      "P6 Dosing Nutrisi B"
    };

    lcdBaris(0, "== UJI RELAI AUTO ==", now);
    if (g_k.ujiAktif && g_k.ujiIdx >= 1 && g_k.ujiIdx <= 6) {
      snprintf(l, sizeof(l), "Uji: %-15s", ujiNama[g_k.ujiIdx - 1]);
      lcdBaris(1, l, now);
      snprintf(l, sizeof(l), "Status: ON (%u/6)", g_k.ujiIdx);
      lcdBaris(2, l, now);
      lcdBaris(3, "Klik/Tahan = Batal  ", now);
    } else {
      lcdBaris(1, "Pengujian Selesai!  ", now);
      lcdBaris(2, "Semua pompa normal. ", now);
      lcdBaris(3, "Klik untuk kembali  ", now);
    }
    return;
  }
}

static void menuLcdKirim(uint32_t now) {
  if (kontrolTundaSensor()) return;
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

// ---- tombol: 1 = tekan singkat, 2 = tekan lama, 0 = tidak ada
static uint8_t menuTombol(uint32_t now) {
  bool t = halTombolTekan();
  uint8_t ev = 0;
  if (t && !g_m.tekan) {
    if (lewat(now, g_m.tTekan, TOMBOL_DEBOUNCE_MS)) {
      g_m.tekan = true;
      g_m.tTekan = now;
      g_m.sudahPanjang = false;
    }
  } else if (t && g_m.tekan) {
    if (!g_m.sudahPanjang && lewat(now, g_m.tTekan, TOMBOL_TAHAN_MS)) {
      g_m.sudahPanjang = true;
      ev = 2;
    }
  } else if (!t && g_m.tekan) {
    if (lewat(now, g_m.tTekan, TOMBOL_DEBOUNCE_MS)) {
      g_m.tekan = false;
      g_m.tTekan = now;
      if (!g_m.sudahPanjang) ev = 1;
    }
  } else if (!t) {
    g_m.tTekan = now;
  }
  return ev;
}

static void menuPilih(uint32_t now) {
  switch (g_m.layar) {
    case LY_MENU:
      switch (g_m.kursor) {
        case 0:
          kontrolSetMode(g_k.mode ? 0 : 1, now);
          menuPesan(g_k.mode ? "Mode: MANUAL" : "Mode: OTOMATIS", now);
          break;
        case 1:
          if (g_k.mode) { g_m.layar = LY_POMPA; g_m.kursor = 0; }
          else menuPesan("Pilih mode MANUAL", now);
          break;
        case 2:
          if (g_k.mode) { g_m.layar = LY_KIPAS; }
          else menuPesan("Pilih mode MANUAL", now);
          break;
        case 3:
          if (g_k.mode) { kontrolMulaiUji(now); g_m.layar = LY_UJI; }
          else menuPesan("Pilih mode MANUAL", now);
          break;
        case 4:
          kontrolResetRefill();
          menuPesan("Refill di-reset", now);
          break;
        case 5:
          kontrolResetDosing();
          menuPesan("Dosing di-reset", now);
          break;
        default:
          g_m.layar = LY_BERANDA;
          break;
      }
      break;

    case LY_POMPA:
      if (g_m.kursor < 6) {
        uint8_t k = (uint8_t)(g_m.kursor + 1);
        if (!kontrolManualPompa(k, !g_akt.aktif(k), now)) {
          menuPesan(g_akt.relaiOk ? "Ditolak (interlock)" : "Relai ERR (I2C)", now);
        }
      } else {
        g_m.layar = LY_MENU;
        g_m.kursor = 1; // kembali ke kursor Kontrol Pompa
      }
      break;

    case LY_KIPAS:
      menuPesan("Kipas disimpan", now);
      g_m.layar = LY_MENU;
      g_m.kursor = 2; // kembali ke kursor Atur Kipas
      break;

    case LY_UJI:
      kontrolBatalUji(now);
      menuPesan("Uji dihentikan", now);
      g_m.layar = LY_MENU;
      g_m.kursor = 3;
      break;

    default:
      break;
  }
}

static void menuKembali(uint32_t now) {
  if (g_k.ujiAktif) {
    kontrolBatalUji(now);
    if (g_m.layar == LY_UJI) { g_m.layar = LY_MENU; return; }
  }
  switch (g_m.layar) {
    case LY_BERANDA:
      g_m.halBeranda = 0; // kembali ke halaman dashboard utama
      break;
    case LY_UJI:
      kontrolBatalUji(now);
      g_m.layar = LY_MENU;
      break;
    case LY_MENU:
      g_m.layar = LY_BERANDA;
      break;
    case LY_POMPA:
      g_m.layar = LY_MENU;
      g_m.kursor = 1;
      break;
    case LY_KIPAS:
      g_m.layar = LY_MENU;
      g_m.kursor = 2;
      break;
    default:
      g_m.layar = LY_MENU;
      g_m.kursor = 0;
      break;
  }
}

static void menuUpdate(uint32_t now) {
  int e = halEncoderGerak();
  uint8_t tb = menuTombol(now);

  if (e || tb) {
    g_m.sentuhTerakhir = now;
    if (g_k.mode == 1) g_k.aktivitasT = now;
  }

  if (g_m.adaPesan && !belumSampai(now, g_m.pesanSampai)) {
    g_m.adaPesan = false;
  }

  // 1. TEKAN LAMA (TOMBOL DITAHAN > 800 ms) -> KEMBALI
  if (tb == 2) {
    if (g_m.layar == LY_BERANDA) {
      g_m.halBeranda = 0; // reset ke dashboard
    } else {
      menuKembali(now);
    }
  }
  // 2. DI HALAMAN BERANDA
  else if (g_m.layar == LY_BERANDA) {
    if (tb == 1) {
      // Tekan singkat (klik) -> Masuk MENU UTAMA
      g_m.layar = LY_MENU;
      g_m.kursor = 0;
    } else if (e != 0) {
      // Putar encoder -> Pindah halaman monitor (0..4)
      int h = (int)g_m.halBeranda + e;
      if (h < 0) h = N_HAL_BERANDA - 1;
      else if (h >= (int)N_HAL_BERANDA) h = 0;
      g_m.halBeranda = (uint8_t)h;
    }
  }
  // 3. DI DALAM MENU / SUBMENU
  else {
    if (e != 0) {
      if (g_m.layar == LY_MENU) {
        int k = (int)g_m.kursor + e;
        g_m.kursor = (uint8_t)(k < 0 ? 0 : (k >= N_MENU ? N_MENU - 1 : k));
      } else if (g_m.layar == LY_POMPA) {
        int k = (int)g_m.kursor + e;
        g_m.kursor = (uint8_t)(k < 0 ? 0 : (k > 6 ? 6 : k));
      } else if (g_m.layar == LY_KIPAS) {
        int p = (int)g_k.kipasManualPersen + 10 * e;
        p = p < 0 ? 0 : (p > 100 ? 100 : p);
        kontrolManualKipas((uint8_t)p, now);
      }
    }
    if (tb == 1) {
      menuPilih(now);
    }
  }

  // Pengaman bila uji selesai otomatis
  if (g_m.layar == LY_UJI && !g_k.ujiAktif && g_k.mode == 0) {
    g_m.layar = LY_MENU;
  }

  // Timeout: bila tidak disentuh sekian lama -> kembali ke Beranda (Hal 0)
  if (g_m.layar != LY_BERANDA && lewat(now, g_m.sentuhTerakhir, MENU_TIMEOUT_MS)) {
    if (g_m.layar == LY_UJI) kontrolBatalUji(now);
    g_m.layar = LY_BERANDA;
    g_m.halBeranda = 0;
  }

  menuGambar(now);
  menuLcdKirim(now);
}
