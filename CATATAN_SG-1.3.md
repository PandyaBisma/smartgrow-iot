# SG-1.3 — perubahan dari SG-1.2
1. pH sebagai syarat dosing dan P2 kini bisa DIMATIKAN lewat konfigurasi.h (SG_PH_KUNCI_DOSING, SG_PH_KUNCI_P2).
   BAWAAN = 1 (hidup): sama dengan Simulink dan BAB III (pH 5,5-6,5). Alat tidak punya pengatur pH, jadi pH awal larutan
   diatur manual sebelum uji. Bila pH tidak mungkin diatur: ubah keduanya ke 0 (pH hanya dipantau; tetap masuk FIS,
   LCD, log) DAN ubah BAB III + Simulink.
2. Versi program di log: SG-1.3. Semua isi SG-1.2 lain tetap (urutan P5->P6->P4, validitas sensor, relai 100 kHz).
Uji simulasi: g++ -std=c++17 -O1 -DSIMULASI -I. -I../smart_garden uji_sim.cpp -o uji_sim && ./uji_sim   (274 cek, bawaan)
pH tidak jadi syarat: tambahkan -DSG_PH_KUNCI_DOSING=0 -DSG_PH_KUNCI_P2=0 (273 cek).
3. smart_garden.ino: #include <MQTT.h> (bersyarat) ditaruh sebelum #include lain agar tab IoT yang memakai MQTTClient bisa dikompilasi.
4. Varian IoT: iot_pandya.ino = kode Pandya (EMQX/MQTT TLS) dengan callback dipindah ke lambda (+). SSID, password, broker, user/password EMQX, dan sertifikat CA MASIH PLACEHOLDER. Library: MQTT (Joel Gaehwiler). Belum dikompilasi dengan library aslinya oleh saya.
