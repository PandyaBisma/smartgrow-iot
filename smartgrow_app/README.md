# SmartGrow - Mobile IoT Dashboard & Remote Control Vertical Garden

Aplikasi mobile Flutter untuk pemantauan (*monitoring*) dan kendali jarak jauh (*remote override*) sistem Smart Vertical Garden berbasis ESP32, protokol MQTT, dan Firebase Realtime Database. Dikembangkan berdasarkan Laporan Tugas Akhir:
**"RANCANG BANGUN ARSITEKTUR IOT DAN DASHBOARD MONITORING REAL-TIME UNTUK INTEGRASI SISTEM KENDALI VERTICAL GARDEN"**
Oleh: **Pandya Arsa Bisma (NIM 21060122140169)** — Teknik Elektro, Fakultas Teknik, Universitas Diponegoro Semarang (2026).

---

## 📱 Kesesuaian Desain & Fitur Laporan

Aplikasi ini mengimplementasikan 100% desain dari berkas Figma `APLIKASI_TA.fig` dengan palet warna dan komponen presisi:
- **Warna Utama**: Forest Green (`#1D7032`), Nature Green (`#46A64F`), Lime Green (`#BDEA4A`), Dark Floating Nav (`#10281A`), Soft Grey Background (`#F3F7F4`).
- **5 Halaman Utama Sesuai Figma & Laporan**:
  1. `1-login 1`: Autentikasi Pengguna (Firebase Auth / Mode Demo mandiri, validasi input, toggle visibilitas sandi, dialog lupa sandi, tombol satu-ketuk pengisian akun demo).
  2. `2-halaman-utama 1` (Beranda): Header hijau melengkung, sapaan dinamis (*Selamat pagi/siang/sore/malam*), pil status koneksi interaktif (*Sistem terhubung / Perangkat terputus* dengan modal diagnostik sistem), pil status pompa & kipas, ringkasan 3 parameter (*Suhu, Lembap, Tanah*), kartu grid 4 Section (*Section 1 s.d. 4*) lengkap dengan bar kelembapan tanah dan badge status (*Normal, Kering, Basah*), serta tautan cepat ke Kendali dan Riwayat.
  3. `3-data-realtime 1`: Pemantauan tanaman secara langsung tanpa *polling* (mekanisme listener/stream), *Gauge Ring* melingkar kelembapan tanah, tren kestabilan (*Optimal, Stabil, Naik, Turun*), waktu pembaruan (*Terakhir update*), 6 kotak parameter interaktif (*Suhu, Udara, Cahaya, pH, TDS, Status Aktuator*) yang jika diketuk memunculkan dialog spesifikasi sensor dan nilai ambang batas sesuai BAB III, serta grafik garis suhu 24 jam dengan titik indikator "Kini".
  4. `4-data-historis 1`: Visualisasi data historis dengan filter rentang waktu: **Harian (24 jam)**, **Mingguan (7 hari)**, dan **Bulanan (30 hari)**; kartu statistik dinamis (*Rata-rata, Tertinggi, Terendah*); pemilih metrik (*Suhu, Udara, Tanah, pH, TDS*); grafik batang (*Bar Chart*) interaktif dengan *tooltip* detail saat batang diketuk; tombol ekspor/salin CSV; dan daftar rekaman terbaru beserta modal tampilan tabel data historis lengkap.
  5. `5-kendali-jarak-jauh 1`: Fitur kendali jarak jauh (*remote override*) untuk menyalakan/mematikan pompa nutrisi dan kipas sirkulasi (mengambil alih logika Fuzzy ESP32). Dilengkapi tombol bulat besar "Siram Sekarang" dengan efek *halo pulse* dan *digital countdown timer*, pilihan durasi penyiraman (*3 mnt, 5 mnt, 10 mnt, 15 mnt*), sakelar *override* aktuator, tombol pengembalian kendali ke otomatis (*Kembali otomatis*), tombol pengujian relai P1..P6 (*Uji Relai*), tombol *reset* kegagalan sistem (*Reset Refill* dan *Reset Dosing*), banner umpan balik pengiriman perintah via MQTT/Firebase, serta riwayat log eksekusi.
  6. **Setelan & Diagnostik**: Manajemen sesi pengguna, tombol simulasi pemutusan koneksi untuk menguji *handling offline*, percepatan demo 10× (*fast demo*), informasi arsitektur 3 lapisan IoT (*Perception, Network, Application*), dialog info Tugas Akhir, dan pembersihan log.

---

## 🛠️ Panduan Membuka & Menjalankan di Android Studio

Proyek ini telah dikonfigurasi secara lengkap untuk **Android Studio** dan **Flutter SDK 3.50+ / Dart 3.14+** dengan kompatibilitas penuh:
- **Gradle Version**: 9.5.0
- **Android Gradle Plugin (AGP)**: 9.3.1
- **Kotlin**: 2.4.20
- **Java / JDK**: OpenJDK 21 (Bundled dengan Android Studio di `jbr`)
- **Min SDK**: 23 (Android 6.0+) — Menjamin kompatibilitas Firebase tanpa error *manifest merger*
- **Compile & Target SDK**: 35 / 36

### Langkah Membuka di Android Studio:
1. Buka **Android Studio**.
2. Pilih menu **File > Open...** lalu arahkan ke folder:
   ```
   c:\Users\PANDYA\Downloads\smart_garden_SG-1.3_IoT\smartgrow_app
   ```
3. Tunggu hingga proses Gradle Sync selesai (otomatis membaca SDK dari `android/local.properties`).
4. Pilih target perangkat (Emulator Android atau HP fisik yang terhubung via USB Debugging).
5. Klik tombol hijau **Run ▶** (atau tekan `Shift + F10`).

### Kredensial Login Demo:
- **Username**: `user`
- **Sandi**: `smartgrow`
*(Tersedia tombol pintas **"Isi akun demo (user / smartgrow)"** pada layar login untuk pengisian instan).*

---

## 🌐 Menghubungkan ke Firebase Realtime Database & Broker EMQX

Secara *default*, aplikasi berjalan dalam **Mode Demo Mandiri (Simulated Mode)** sehingga siap didemokan langsung tanpa ketergantungan koneksi server.

Untuk mengaktifkan sinkronisasi nyata ke Firebase Realtime Database (sesuai proyek Tugas Akhir `smartgrow-71b83`):
1. Buka berkas `lib/config.dart`:
   ```dart
   static const bool useFirebase = true;
   ```
2. Jalankan konfigurasi FlutterFire melalui terminal:
   ```bash
   flutterfire configure --project=smartgrow-71b83
   ```
3. Struktur simpul Firebase Realtime Database yang digunakan:
   - `devices/vgarden-01/status/lastSeen` : *Epoch timestamp (ms) dari ESP32*
   - `devices/vgarden-01/sections/0..3` : `{soil, temp, hum, ph, tds, lux}`
   - `devices/vgarden-01/actuators/pump` : `{on, auto, section, endsAt}`
   - `devices/vgarden-01/actuators/fan` : `{on, auto}`
   - `devices/vgarden-01/commands/pump` : `{on, auto, section, durationMin, by, ts}`
   - `devices/vgarden-01/commands/fan` : `{on, auto, by, ts}`
   - `devices/vgarden-01/history/<sec>/<epoch>` : `{temp, hum, soil, ph, tds}`
   - `devices/vgarden-01/logs/<id>` : `{t, text, result}`

---

## 🧪 Validasi Pengujian Kode

Proyek ini telah melalui validasi otomatis:
- `flutter analyze` : **No issues found!** (0 error, 0 warning)
- `flutter test` : **All tests passed!** (100% lulus pengujian widget dan render smoke test)
- `gradlew app:tasks` : **BUILD SUCCESSFUL** (Sinkronisasi konfigurasi build Gradle berhasil)
