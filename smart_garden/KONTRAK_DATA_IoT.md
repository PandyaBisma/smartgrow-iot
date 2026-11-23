# Kontrak Data IoT ↔ Kendali (Smart Vertical Garden) — firmware SG-1.3

Dokumen ini untuk Pandya. Kode kendali (core 1) dan kode IoT (core 0) berjalan di ESP32 yang sama. Aturan di bawah mencegah dua kode saling mengganggu.

## 1. Aturan
1. Kode IoT hanya di tab `iot_pandya.ino`, di dalam `iotMulai()` (sekali, dari `setup()`) dan `iotTugasPeriodik(data)` (tiap `IOT_PERIODE_MS` = 1000 ms, task terpisah di **core 0**).
2. **Baca data** hanya lewat parameter `data` (salinan konsisten dari `salinData()`). Jangan menulis ke `g_data`.
3. **Kirim perintah** hanya lewat `bool iotPerintah(const char* teks)`. Jangan memanggil fungsi aktuator atau kontrol. Jangan menyentuh pin pompa/kipas.
4. Jangan memakai `delay()` di `loop()`. Jangan mencetak banyak ke `Serial` (log dipakai untuk pengujian).
5. Parameter rancangan (jeda, batas, setpoint) **tidak** dapat diubah dari IoT. Hanya perintah di bagian 3.
6. Firmware adalah penentu akhir keselamatan. Perintah yang melanggar aturan **ditolak**, dan aplikasi harus menampilkan penolakan.

## 2. Data keluar (`struct DataSistem`, diperbarui tiap 100 ms)
Nilai tidak tersedia = `NAN` (mis. sensor belum siap 6 detik pertama).

| Field | Satuan / nilai | Arti | Rentang tampilan |
|---|---|---|---|
| `ms` | ms | waktu alat (millis, membungkus ±49 hari) | – |
| `mode` | 0 / 1 | 0 otomatis, 1 manual | – |
| `proses` | 0–3 | 0 idle, 1 irigasi, 2 refill, 3 dosing | – |
| `suhuUdara` | °C | rata-rata DHT22 yang valid | 15–35 |
| `rhUdara` | % | kelembapan udara | 0–100 |
| `tanah[0..2]`, `tanahRata` | % | kelembapan media tingkat 1–3 dan rata-rata | 0–100 |
| `tds` | ppm | TDS larutan tandon 2 | 0–1000 |
| `ph` | – | pH pembacaan sensor | 0–14 |
| `phLogika` | – | pH yang dipakai logika (dibekukan saat pengadukan dan 60 s sesudahnya) | 0–14 |
| `levelPersen` | % | level tandon 2 | 0–100 |
| `zKipas`, `zIrigasi`, `zDosing`, `zRefill` | 0–100 | keluaran FIS mentah | 0–100 |
| `dutyKipas` | % | duty kipas yang diterapkan | 0–100 |
| `pwmKipas` | 0–255 | nilai PWM kipas | – |
| `pompaAktif` | bit | bit (k−1) = 1 bila pompa k menyala (P1..P6), **hanya yang terkonfirmasi modul relai**. Tidak dapat dipercaya bila `relaiOk` = 0 | – |
| `relaiOk` | 0/1 | 1 = komunikasi ke modul relai (PCF8574) normal. **0 = gangguan: status relai tidak diketahui**, perintah pompa baru ditolak. Tampilkan alarm | – |
| `statusSensor[4]` | 0–3 | validitas bacaan DHT1, DHT2, ADS1115 (pH+TDS), HC-SR04 (level): 0 belum ada, 1 baru, 2 lama (satu bacaan terlewat, masih dipakai), 3 **gagal** (nilai tidak dipakai untuk keputusan). Tampilkan nilai sensor berstatus 3 sebagai "tidak tersedia" | – |
| `dosingTahan` | 0/1 | siklus dosing sedang ditahan (syarat dilanggar, sensor tidak valid, atau relai gangguan). Otomatis dilanjutkan bila syarat terpenuhi | – |
| `tandonSiap` | 0/1 | larutan layak untuk irigasi P2 | – |
| `refillGagal` | 0/1 | pengisian melewati batas waktu, **terkunci** sampai `reset refill` | – |
| `dosingGagal` | 0/1 | dosing sudah N siklus tetapi belum membaik, **terkunci** sampai `reset dosing` | – |
| `nPulsaDosing` | 0–3 | siklus dosing berturut-turut | – |
| `mlA`, `mlB` | mL | volume nutrisi A/B kumulatif **sejak alat hidup** (estimasi dari kalibrasi; reset saat alat restart) | – |
| `perintahOk`, `perintahTolak` | cacah | jumlah perintah IoT yang dijalankan / ditolak sejak hidup | – |

Zona layak (untuk pewarnaan indikator): TDS 450–600 ppm, pH 5,5–6,5, level ≥ 40 %.
Dosing hanya berjalan bila pH 5,5–6,5, level ≥ 40 %, P3 tidak aktif, dan sensor pH/TDS serta level valid (pH sebagai syarat bisa dimatikan di `konfigurasi.h`: `SG_PH_KUNCI_DOSING` / `SG_PH_KUNCI_P2`; bawaan = 1). Alat tidak punya pengatur pH: pH di luar rentang tidak dikoreksi alat, tampilkan sebagai peringatan "atur pH manual". Urutan satu siklus: P5 → P6 → P4 (aduk 300 s) → tunggu 60 s.
Proses berlangsung: irigasi ≤ 20 s, refill beberapa menit, dosing ±6 menit per siklus. Pembaruan 1 s sudah cukup.

## 3. Perintah masuk (teks, maksimum 39 karakter)
`iotPerintah()` mengembalikan `false` bila antrean penuh (4 perintah) atau teks tidak sah. Perintah dijalankan satu per iterasi loop (≤ beberapa ms). **Konfirmasi:** bandingkan `perintahOk`/`perintahTolak` sebelum dan sesudah perintah dikirim.

| Teks | Efek | Syarat |
|---|---|---|
| `mode auto` / `mode manual` | ganti mode (semua aktuator OFF saat ganti) | – |
| `pump N on` / `pump N off` (N = 1..6) | pompa N | mode manual; P1 dan P2 tidak boleh bersamaan; mati otomatis 30 s |
| `pulse N DETIK` (0,1–30) | pompa N menyala sekian detik | mode manual |
| `fan PERSEN` (0–100) | duty kipas | mode manual |
| `uji` | uji relai P1..P6 berurutan, 2 s tiap pompa | mode manual |
| `reset refill` / `reset dosing` | membuka kunci setelah kegagalan | – |

Aturan penting untuk aplikasi:
- Mode manual **kembali otomatis sendiri** setelah 10 menit tanpa aktivitas (menu alat, Serial, atau perintah IoT). Kipas manual harus dikirim ulang bila ingin tetap menyala.
- Pompa manual mati otomatis 30 s. Tombol "nyalakan terus" tidak boleh dijanjikan di aplikasi.
- Tampilkan alarm saat `refillGagal` atau `dosingGagal` = 1, dengan tombol reset yang mengirim perintah yang sesuai.
- Tampilkan alarm saat `relaiOk` = 0 atau ada `statusSensor` = 3. Jangan menampilkan keadaan pompa sebagai pasti selama `relaiOk` = 0.
- Perintah pompa ditolak firmware selama `relaiOk` = 0 (periksa `perintahTolak`).

## 4. Contoh bentuk data (angka hanya ilustrasi format, bukan hasil pengukuran)
```json
{"ms":123456,"mode":0,"proses":0,"suhu":27.3,"rh":68.0,"tanah":[55,52,50],"tds":520,"ph":6.1,
 "level":62,"z":{"kipas":50,"irigasi":0,"dosing":0,"refill":0},"pompa":0,"siap":1,
 "refillGagal":0,"dosingGagal":0}
```

## 5. Hal yang perlu diputuskan Pandya (di luar kontrak ini)
Protokol (MQTT/HTTP), broker/server, otentikasi (perintah pompa dari internet wajib terautentikasi), perilaku saat WiFi putus (alat tetap berjalan otomatis; perintah tertunda tidak dikirim ulang), penyimpanan riwayat.
