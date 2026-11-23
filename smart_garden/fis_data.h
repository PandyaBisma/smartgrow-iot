// ===== DIBUAT OTOMATIS oleh buat_fis_data.py dari file .fis. JANGAN diedit dengan tangan. =====
// Jika file .fis berubah, jalankan ulang generator lalu salin fis_data.h yang baru.

// FIS_Kipas_Sugeno.fis  (md5 9b0a44aa)
const FisSpec FIS_KIPAS = {
  "FIS_Kipas_Sugeno", 2, 1, 9,
  {15, 0, 0}, {35, 100, 0},
  {3, 3, 0},
  { // fungsi keanggotaan masukan (trapmf a b c d)
    {{15, 15, 20, 23}, {20, 23, 26, 28}, {26, 28, 35, 35}},
    {{0, 0, 50, 60}, {50, 60, 75, 80}, {75, 80, 100, 100}},
    {{0,0,0,0},{0,0,0,0},{0,0,0,0}},
  },
  {3, 0},
  { // konstanta keluaran Sugeno orde nol
    {0, 50, 100},
    {0,0,0},
  },
  { // aturan: indeks fungsi keanggotaan masukan (mulai 1)
    {1, 1, 0},
    {1, 2, 0},
    {1, 3, 0},
    {2, 1, 0},
    {2, 2, 0},
    {2, 3, 0},
    {3, 1, 0},
    {3, 2, 0},
    {3, 3, 0},
  },
  { // aturan: indeks konstanta keluaran (mulai 1)
    {1, 0},
    {1, 0},
    {2, 0},
    {1, 0},
    {1, 0},
    {2, 0},
    {3, 0},
    {3, 0},
    {3, 0},
  }
};

// FIS_Irigasi_Sugeno.fis  (md5 c93f9a69)
const FisSpec FIS_IRIGASI = {
  "FIS_Irigasi_Sugeno", 2, 1, 9,
  {15, 0, 0}, {35, 100, 0},
  {3, 3, 0},
  { // fungsi keanggotaan masukan (trapmf a b c d)
    {{15, 15, 20, 23}, {20, 23, 26, 28}, {26, 28, 35, 35}},
    {{0, 0, 25, 40}, {25, 40, 65, 75}, {65, 75, 100, 100}},
    {{0,0,0,0},{0,0,0,0},{0,0,0,0}},
  },
  {3, 0},
  { // konstanta keluaran Sugeno orde nol
    {0, 50, 100},
    {0,0,0},
  },
  { // aturan: indeks fungsi keanggotaan masukan (mulai 1)
    {1, 1, 0},
    {2, 1, 0},
    {3, 1, 0},
    {1, 2, 0},
    {2, 2, 0},
    {3, 2, 0},
    {1, 3, 0},
    {2, 3, 0},
    {3, 3, 0},
  },
  { // aturan: indeks konstanta keluaran (mulai 1)
    {2, 0},
    {3, 0},
    {3, 0},
    {1, 0},
    {1, 0},
    {2, 0},
    {1, 0},
    {1, 0},
    {1, 0},
  }
};

// FIS_Fertigasi_Sugeno.fis  (md5 7695a235)
const FisSpec FIS_FERTIGASI = {
  "FIS_Fertigasi_Sugeno", 3, 2, 27,
  {0, 0, 0}, {1000, 14, 100},
  {3, 3, 3},
  { // fungsi keanggotaan masukan (trapmf a b c d)
    {{0, 0, 400, 450}, {400, 450, 600, 650}, {600, 650, 1000, 1000}},
    {{0, 0, 5, 5.5}, {5, 5.5, 6.5, 7}, {6.5, 7, 14, 14}},
    {{0, 0, 25, 40}, {25, 40, 60, 75}, {60, 75, 100, 100}},
  },
  {3, 2},
  { // konstanta keluaran Sugeno orde nol
    {0, 50, 100},
    {0, 100, 0},
  },
  { // aturan: indeks fungsi keanggotaan masukan (mulai 1)
    {1, 1, 1},
    {1, 2, 1},
    {1, 3, 1},
    {2, 1, 1},
    {2, 2, 1},
    {2, 3, 1},
    {3, 1, 1},
    {3, 2, 1},
    {3, 3, 1},
    {1, 1, 2},
    {1, 2, 2},
    {1, 3, 2},
    {2, 1, 2},
    {2, 2, 2},
    {2, 3, 2},
    {3, 1, 2},
    {3, 2, 2},
    {3, 3, 2},
    {1, 1, 3},
    {1, 2, 3},
    {1, 3, 3},
    {2, 1, 3},
    {2, 2, 3},
    {2, 3, 3},
    {3, 1, 3},
    {3, 2, 3},
    {3, 3, 3},
  },
  { // aturan: indeks konstanta keluaran (mulai 1)
    {1, 2},
    {1, 2},
    {1, 2},
    {1, 2},
    {1, 2},
    {1, 2},
    {1, 2},
    {1, 2},
    {1, 2},
    {1, 1},
    {2, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {3, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
  }
};

// Sidik jari (md5 8 karakter pertama) tiap file .fis, urutan: kipas, irigasi, fertigasi
const char* const FIS_MD5[3] = {"9b0a44aa", "c93f9a69", "7695a235"};
