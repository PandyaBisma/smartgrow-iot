# 🌱 SmartGrow — IoT Vertical Garden System

> **Rancang Bangun Arsitektur IoT dan Dashboard Monitoring Real-Time untuk Integrasi Sistem Kendali Vertical Garden**  
> *Tugas Akhir Sarjana Teknik Elektro · Universitas Diponegoro Semarang (2026)*  
> **Penulis**: Pandya Arsa Bisma (NIM: 21060122140169)

---

## 📌 Ringkasan Proyek

SmartGrow adalah ekosistem Internet of Things (IoT) terintegrasi untuk pemantauan dan pengendalian irigasi tanaman *vertical garden* secara otomatis dan manual jarak jauh. Sistem menggabungkan mikrokontroler ESP32 dengan logika *Fuzzy Sugeno*, protokol komunikasi aman **MQTT over TLS (Port 8883)** melalui **EMQX Cloud Serverless**, jembatan sinkronisasi dua arah ke **Firebase Realtime Database**, serta aplikasi mobile **Flutter** dengan tampilan antarmuka interaktif dan fitur *pull-to-refresh*.

---

## 🏗️ Arsitektur & Komponen Sistem

Proyek ini terbagi ke dalam 3 komponen utama:

```
smart_garden_SG-1.3_IoT/
├── smart_garden/              # [ESP32 Firmware] FreeRTOS dual-core, Fuzzy Sugeno, sensor & aktuator
├── mqtt_firebase_bridge/      # [Bridge Service] Node.js sinkronisasi EMQX Cloud <-> Firebase RTDB
├── smartgrow_app/             # [Flutter App] Dashboard mobile Android (Real-time monitoring & remote control)
├── SmartGrow_Design_System.html # [UI Mockup] Dokumentasi visual desain interaktif 1:1 & token warna
└── SmartGrow_Design_System.fig  # [Figma] File desain master komponen & antarmuka
```

### 1. Modul ESP32 (`smart_garden/`)
- **Mikrokontroler**: ESP32 DevKit V4 dual-core (Core 0 untuk komunikasi IoT MQTT TLS; Core 1 untuk loop kendali sensor & aktuator).
- **Sensor**: 3x Capacitive Soil Moisture Sensor (Tingkat 1, 2, 3), 1x DHT22 (Suhu & Kelembapan Udara), Sensor pH & TDS.
- **Aktuator**: Pompa irigasi utama, pompa dosing nutrisi, kipas ventilasi.
- **Logika Kontrol**: Algoritma Logika Fuzzy Sugeno tersemat (*embedded*).

### 2. Node.js MQTT-Firebase Bridge (`mqtt_firebase_bridge/`)
- Mengonsumsi data telemetri real-time dari broker **EMQX Cloud Serverless** via MQTT TLS.
- Menghitung rata-rata sensor (*weighted average*) dan menyinkronkan data ke node `devices/<deviceId>/sections` dan `status` di **Firebase Realtime Database**.
- Mendengarkan antrean perintah kontrol dari Firebase (`devices/<deviceId>/commands`) dan meneruskannya ke ESP32.

### 3. Aplikasi Mobile Flutter (`smartgrow_app/`)
- **Dashboard Beranda**: Status koneksi sistem, ringkasan kelembapan tanah, suhu, dan navigasi cepat.
- **Monitoring Real-Time**: Ring gauge persentase kelembapan tanah, status trend, dan grafik real-time.
- **Kendali Jarak Jauh**: Tombol siram dinamis interaktif (*hold-to-water*) dengan animasi ketinggian gelombang air sinusoidal mengikuti data kelembapan tanah real-time.
- **Riwayat Data**: Agregasi rata-rata per jam selama 24 jam dengan grafik spline dan fitur ekspor CSV.
- **Pull-to-Refresh**: Tarik layar ke bawah pada semua menu untuk me-refresh snapshot data langsung dari Firebase.

---

## 🚀 Panduan Memulai (Quick Start)

### Prasyarat:
1. **Node.js** (v18.0 atau lebih baru) & npm.
2. **Flutter SDK** (v3.24+ / Dart 3.5+).
3. **Arduino IDE** (dengan board ESP32 v2.0+ dan pustaka `MQTT` by Joel Gaehwiler & `ArduinoJson`).
4. Akun **Firebase** (Realtime Database & Authentication) dan akun **EMQX Cloud**.

---

### Langkah 1: Setup MQTT-Firebase Bridge
1. Masuk ke folder bridge:
   ```bash
   cd mqtt_firebase_bridge
   npm install
   ```
2. Buat file `.env` dari template:
   ```bash
   cp .env.example .env
   ```
   Buka file `.env` dan masukkan kredensial EMQX broker serta URL Firebase RTDB Anda.
3. Letakkan kunci privat Firebase Admin SDK Anda di folder ini dan beri nama `serviceAccountKey.json` (lihat template `serviceAccountKey.json.example`).
4. Jalankan bridge:
   ```bash
   node bridge.js
   ```

---

### Langkah 2: Setup ESP32 Firmware
1. Buka folder `smart_garden/` di Arduino IDE.
2. Buka berkas `iot_pandya.ino`.
3. Konfigurasikan kredensial koneksi:
   ```cpp
   static const char* IOT_WIFI_SSID = "NAMA_WIFI_ANDA";
   static const char* IOT_WIFI_PASS = "PASSWORD_WIFI_ANDA";
   static const char* IOT_BROKER    = "xxx.emqxsl.com"; // Host EMQX Cloud
   static const char* IOT_USER      = "USERNAME_EMQX";
   static const char* IOT_PASS      = "PASSWORD_EMQX";
   ```
4. Masukkan isi sertifikat CA TLS EMQX Cloud pada blok `IOT_CA_CERT`.
5. Upload kode ke ESP32 DevKit V4.

---

### Langkah 3: Setup & Menjalankan Aplikasi Flutter
1. Masuk ke direktori aplikasi:
   ```bash
   cd smartgrow_app
   ```
2. Salin template konfigurasi Firebase Android:
   ```bash
   cp android/app/google-services.json.example android/app/google-services.json
   ```
   *(Atau jalankan `flutterfire configure` untuk menghasilkan `google-services.json` dan `firebase_options.dart` secara otomatis).*
3. Unduh seluruh dependensi Flutter:
   ```bash
   flutter pub get
   ```
4. Jalankan aplikasi di emulator atau HP Android fisik:
   ```bash
   flutter run
   ```
5. Untuk membuat file instalasi APK rilis:
   ```bash
   flutter build apk --release
   ```

---

## 🔒 Catatan Keamanan (Security Policy)

Repositori publik ini **telah disanitasi** dan **tidak memuat**:
- Kunci privat Firebase Service Account (`serviceAccountKey.json`).
- Kredensial password broker MQTT & file environment (`.env`).
- File kredensial klien Firebase (`google-services.json`).
- Password jaringan Wi-Fi pribadi.

Seluruh template berkas konfigurasi disediakan dalam format `.example` (`.env.example`, `serviceAccountKey.json.example`, `google-services.json.example`). Pastikan Anda mengisi berkas-berkas tersebut di lingkungan lokal Anda masing-masing tanpa mengunggahnya kembali ke repositori publik.

---

## 📄 Lisensi & Hak Cipta
Hak Cipta © 2026 **Pandya Arsa Bisma**. Departemen Teknik Elektro, Fakultas Teknik, Universitas Diponegoro.  
Dikembangkan untuk keperluan penelitian Tugas Akhir akademik.
