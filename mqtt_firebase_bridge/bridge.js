/**
 * =============================================================================
 * SmartGrow: MQTT (EMQX Cloud Serverless) <--> Firebase Realtime Database Bridge
 * =============================================================================
 * Berdasarkan Laporan Tugas Akhir:
 * "RANCANG BANGUN ARSITEKTUR IOT DAN DASHBOARD MONITORING REAL-TIME
 *  UNTUK INTEGRASI SISTEM KENDALI VERTICAL GARDEN"
 * Penulis: Pandya Arsa Bisma (NIM 21060122140169) - Universitas Diponegoro
 *
 * Sequence Diagram:
 *  - Monitoring: ESP32 -> EMQX -> Node.js (Bridge) -> Firebase RTDB -> Flutter
 *  - Kendali:    Flutter -> Firebase RTDB -> Node.js (Bridge) -> EMQX -> ESP32
 * =============================================================================
 */

require('dotenv').config();
const mqtt = require('mqtt');
const admin = require('firebase-admin');
const fs = require('fs');
const path = require('path');

// --------------------------- KONFIGURASI -------------------------------------
const DEVICE_ID = process.env.DEVICE_ID || 'vgarden-01';

// EMQX Cloud Serverless (TLS Port 8883)
const MQTT_BROKER = process.env.MQTT_BROKER || 'o211117d.ala.asia-southeast1.emqxsl.com';
const MQTT_PORT   = parseInt(process.env.MQTT_PORT || '8883', 10);
const MQTT_USER   = process.env.MQTT_USER || 'pandya_iot';
const MQTT_PASS   = process.env.MQTT_PASS || 'SmartGrow2026!';

// Topik MQTT (sesuai iot_pandya.ino)
const TOPIC_TELEMETRI = process.env.TOPIC_TELEMETRI || 'allaya/iot/telemetri';
const TOPIC_STATUS    = process.env.TOPIC_STATUS    || 'allaya/iot/status';
const TOPIC_PERINTAH  = process.env.TOPIC_PERINTAH  || 'allaya/iot/perintah';

// Firebase Realtime Database
const FIREBASE_DB_URL = process.env.FIREBASE_DB_URL || 'https://smartgrow-71b83-default-rtdb.asia-southeast1.firebasedatabase.app';
const SERVICE_ACCOUNT_FILE = process.env.FIREBASE_SERVICE_ACCOUNT || path.join(__dirname, 'serviceAccountKey.json');

// Mode Section: 'multi_sensor' (1 ESP untuk vertical garden: Tingkat 1-3 & Rata-rata) atau 'dynamic_esp'
const SECTION_MODE = process.env.SECTION_MODE || 'multi_sensor';
const ESP_TIMEOUT_MS = 60 * 1000; // 60 detik tanpa telemetri dianggap offline
const connectedEsps = new Map(); // Registry ESP aktif: espId -> data

console.log('========================================================');
console.log('   SmartGrow IoT Bridge (EMQX <-> Firebase RTDB)       ');
console.log('========================================================');
console.log(`Perangkat : ${DEVICE_ID}`);
console.log(`EMQX      : ${MQTT_BROKER}:${MQTT_PORT}`);
console.log(`Firebase  : ${FIREBASE_DB_URL}`);
console.log(`Mode ESP  : ${SECTION_MODE} (dinamis mengikuti ESP yang terhubung)`);
console.log('--------------------------------------------------------');

// --------------------------- INISIALISASI FIREBASE ---------------------------
let db;
try {
  let credential;
  if (fs.existsSync(SERVICE_ACCOUNT_FILE)) {
    console.log(`[Firebase] Memuat kredensial dari: ${SERVICE_ACCOUNT_FILE}`);
    const serviceAccount = require(SERVICE_ACCOUNT_FILE);
    credential = admin.credential.cert(serviceAccount);
  } else {
    console.warn(`[Firebase] Berkas ${SERVICE_ACCOUNT_FILE} tidak ditemukan.`);
    console.warn('[Firebase] Menggunakan Google Application Default Credentials / Project ID...');
    credential = admin.credential.applicationDefault();
  }

  admin.initializeApp({
    credential,
    databaseURL: FIREBASE_DB_URL,
  });

  db = admin.database();
  console.log('[Firebase] Terinisialisasi dengan sukses.');
} catch (err) {
  console.error('[Firebase] Gagal inisialisasi Firebase Admin:', err.message);
  console.error('[Firebase] Pastikan serviceAccountKey.json tersedia atau FIREBASE_DB_URL sudah benar.');
}

// Simpul referensi di Firebase Realtime Database
const rootRef      = db ? db.ref(`devices/${DEVICE_ID}`) : null;
const statusRef    = rootRef ? rootRef.child('status') : null;
const sectionsRef  = rootRef ? rootRef.child('sections') : null;
const actuatorsRef = rootRef ? rootRef.child('actuators') : null;
const historyRef   = rootRef ? rootRef.child('history') : null;
const commandsRef  = rootRef ? rootRef.child('commands') : null;
const logsRef      = rootRef ? rootRef.child('logs') : null;

// --------------------------- SEEDER DATA DUMMY 10 HARI -----------------------
async function seed10DaysDummyHistory(force = false) {
  if (!historyRef) return;
  try {
    const snap = await historyRef.child('0').limitToFirst(30).once('value');
    const existingCount = snap.numChildren();
    if (existingCount >= 30 && !force) {
      console.log(`[Seeder] Data historis Firebase sudah lengkap (${existingCount}+ rekaman ditemukan).`);
      return;
    }

    console.log('[Seeder] Menghasilkan data historis dummy untuk 10 hari ke belakang...');
    const nowMs = Date.now();
    const currentHourSec = Math.floor(nowMs / 3600000) * 3600;
    const updates = {};
    const totalHours = 10 * 24; // 240 jam
    let simulatedSoil = 78.0;

    for (let i = totalHours; i >= 0; i--) {
      const hourSec = currentHourSec - (i * 3600);
      const date = new Date(hourSec * 1000);
      const hour = date.getHours();

      // Siklus suhu & kelembapan harian realistis (diurnal)
      const diurnal = Math.sin((hour - 8) * Math.PI / 12);
      const tempNoise = (Math.random() - 0.5) * 0.8;
      const temp = Number((28.5 + (3.8 * diurnal) + tempNoise).toFixed(1));

      const humNoise = (Math.random() - 0.5) * 3.0;
      const hum = Math.round(72 - (14 * diurnal) + humNoise);

      // Fluktuasi kelembapan tanah (evaporasi siang hari & siram otomatis saat kering)
      const evap = (hour >= 7 && hour <= 17) ? (0.9 + Math.random() * 0.6) : (0.2 + Math.random() * 0.2);
      simulatedSoil -= evap;
      if (simulatedSoil < 42 || ((hour === 7 || hour === 16) && simulatedSoil < 65)) {
        simulatedSoil += (28.0 + Math.random() * 8.0);
      }
      simulatedSoil = Math.max(35, Math.min(88, simulatedSoil));
      const soil = Number(simulatedSoil.toFixed(1));

      const ph = Number((6.25 + (Math.random() - 0.5) * 0.25).toFixed(2));
      const tds = Math.round(840 + (Math.random() - 0.5) * 90);

      updates[hourSec] = {
        temp,
        hum,
        soil,
        ph,
        tds,
        samples: Math.floor(650 + Math.random() * 70),
        lastUpdate: (hourSec * 1000) + 3590000,
      };
    }

    await historyRef.child('0').update(updates);
    console.log(`[Seeder] Berhasil menyimpan ${Object.keys(updates).length} jam data historis (10 hari) ke Firebase RTDB!`);
  } catch (err) {
    console.error('[Seeder] Gagal menulis data dummy historis:', err.message);
  }
}

// Jalankan seeder saat startup
if (process.argv.includes('--seed')) {
  seed10DaysDummyHistory(true);
} else {
  seed10DaysDummyHistory(false);
}

// --------------------------- INISIALISASI MQTT (EMQX) -----------------------
const mqttOptions = {
  host: MQTT_BROKER,
  port: MQTT_PORT,
  protocol: 'mqtts', // TLS/SSL Port 8883
  username: MQTT_USER,
  password: MQTT_PASS,
  rejectUnauthorized: false, // EMQX Cloud Serverless menggunakan sertifikat publik
  reconnectPeriod: 3000,
  clean: true,
  clientId: `bridge-server-${Math.random().toString(16).substring(2, 8)}`,
};

console.log(`[MQTT] Menghubungkan ke ${mqttOptions.protocol}://${MQTT_BROKER}:${MQTT_PORT}...`);
const client = mqtt.connect(mqttOptions);

client.on('connect', () => {
  console.log('[MQTT] Terhubung ke EMQX Cloud Serverless!');
  
  const topicsToSub = [
    TOPIC_TELEMETRI,
    TOPIC_STATUS,
    'allaya/iot/+/telemetri',
    'allaya/iot/+/status',
    'allaya/+/telemetri',
  ];

  client.subscribe(topicsToSub, { qos: 1 }, (err) => {
    if (err) {
      console.error('[MQTT] Gagal subscribe:', err);
    } else {
      console.log(`[MQTT] Subscribed ke topik:\n  - ${topicsToSub.join('\n  - ')}`);
    }
  });

  if (statusRef) {
    statusRef.child('bridgeOnline').set(true);
    statusRef.child('bridgeLastSeen').set(Date.now());
  }
});

client.on('error', (err) => {
  console.error('[MQTT] Error koneksi:', err.message);
});

client.on('close', () => {
  console.warn('[MQTT] Koneksi terputus. Mencoba menghubungkan kembali...');
});

// Buffer untuk agregasi rata-rata data sensor per jam
const hourlyStats = {}; // hourSec -> { count, sumTemp, sumHum, sumSoil, sumPh, sumTds }

let lastTelemetryTime = 0;
// Watchdog timer: jika dalam 45 detik tidak ada paket telemetri baru, tandai offline dan bersihkan data sensor beku
setInterval(() => {
  if (lastTelemetryTime > 0 && Date.now() - lastTelemetryTime > 45000) {
    if (statusRef) {
      statusRef.update({ isOnline: false });
    }
    if (sectionsRef) {
      sectionsRef.remove(); // Hapus data sensor beku agar tidak menggantung di Firebase saat alat mati
    }
  }
}, 10000);

// --------------------------- ARAH 1: ESP32 -> EMQX -> FIREBASE --------------
client.on('message', async (topic, payload) => {
  const text = payload.toString();

  // 1. Status Perangkat (Online / Offline LWT)
  if (topic === TOPIC_STATUS || (topic.startsWith('allaya/') && topic.endsWith('/status'))) {
    console.log(`[MQTT -> Firebase] Status ESP32 (${topic}): ${text}`);
    if (statusRef) {
      const isOnline = text.toLowerCase() === 'online';
      statusRef.update({
        isOnline: isOnline,
        lastStatusUpdate: Date.now(),
      });
      if (!isOnline && sectionsRef) {
        sectionsRef.remove(); // Hapus data sensor beku saat ESP32 offline
      }
    }
    return;
  }

  // 2. Data Telemetri Sensor (mendukung topik tunggal & multi-ESP allaya/iot/<esp_id>/telemetri)
  if (topic === TOPIC_TELEMETRI || (topic.startsWith('allaya/') && topic.endsWith('/telemetri'))) {
    try {
      const data = JSON.parse(text);
      const now = Date.now();
      const epochSec = Math.floor(now / 1000);

      // Identifikasi ID ESP
      const topicParts = topic.split('/');
      let espId = data.esp_id || data.id || data.esp;
      if (!espId && topicParts.length >= 4) {
        espId = topicParts[2]; // misal: allaya/iot/esp2/telemetri -> esp2
      }
      if (!espId) {
        espId = 'ESP32-01'; // Default ID jika single ESP
      }

      const suhu = data.suhu !== null && data.suhu !== undefined ? Number(data.suhu) : 27.5;
      const rh = data.rh !== null && data.rh !== undefined ? Number(data.rh) : 60;
      const tds = data.tds !== null && data.tds !== undefined ? Number(data.tds) : 520;
      const ph = data.ph !== null && data.ph !== undefined ? Number(data.ph) : 6.1;
      const tanah1 = data.tanah1 !== null && data.tanah1 !== undefined ? Number(data.tanah1) : (data.soil !== undefined ? Number(data.soil) : 60);
      const tanah2 = data.tanah2 !== null && data.tanah2 !== undefined ? Number(data.tanah2) : 48;
      const tanah3 = data.tanah3 !== null && data.tanah3 !== undefined ? Number(data.tanah3) : 32;
      const tanahRata = data.tanah_rata !== null && data.tanah_rata !== undefined ? Number(data.tanah_rata) : 55;

      const pompaBit = Number(data.pompa || 0);
      const isPumpOn = pompaBit > 0;
      const isAuto = Number(data.mode || 0) === 0;
      const dutyKipas = Number(data.duty_kipas || 0);
      const isFanOn = dutyKipas > 0;

      if (!rootRef) return;

      lastTelemetryTime = now;

      // Update waktu aktif perangkat (status/lastSeen)
      await statusRef.update({
        isOnline: true,
        lastSeen: now,
        mode: isAuto ? 'auto' : 'manual',
        proses: data.proses || 0,
        relaiOk: data.relai_ok !== undefined ? data.relai_ok : 1,
        rssi: data.rssi || 0,
      });

      // Sesuai Desain Wiring: 1 ESP = 1 Section dengan data rata-rata sensor
      const avgSoil = tanahRata > 0 ? tanahRata : ((tanah1 + tanah2 + tanah3) / 3);

      const secData = [
        {
          name: 'Vertical Garden',
          soil: Number(avgSoil.toFixed(1)),
          temp: suhu,
          hum: rh,
          ph: ph,
          tds: tds,
          online: true,
        },
      ];

      await sectionsRef.set(secData);

      // Update status terkini aktuator
      await actuatorsRef.update({
        pump: {
          on: isPumpOn,
          auto: isAuto,
        },
        fan: {
          on: isFanOn,
          auto: isAuto,
        },
      });

      // Simpan riwayat historis: murni rata-rata data sensor yang diterima per jamnya
      const hourSec = Math.floor(epochSec / 3600) * 3600; // Pembulatan ke awal jam (contoh: 11:00:00)
      if (!hourlyStats[hourSec]) {
        hourlyStats[hourSec] = {
          count: 0,
          sumTemp: 0,
          sumHum: 0,
          sumSoil: 0,
          sumPh: 0,
          sumTds: 0,
        };
      }
      const st = hourlyStats[hourSec];
      st.count += 1;
      st.sumTemp += secData[0].temp;
      st.sumHum += secData[0].hum;
      st.sumSoil += secData[0].soil;
      st.sumPh += secData[0].ph;
      st.sumTds += secData[0].tds;

      // Update rata-rata sensor jam ini ke Firebase
      const hourlyAvg = {
        temp: Number((st.sumTemp / st.count).toFixed(1)),
        hum: Number((st.sumHum / st.count).toFixed(1)),
        soil: Number((st.sumSoil / st.count).toFixed(1)),
        ph: Number((st.sumPh / st.count).toFixed(2)),
        tds: Math.round(st.sumTds / st.count),
        samples: st.count,
        lastUpdate: now,
      };

      await historyRef.child(`0/${hourSec}`).set(hourlyAvg);
      console.log(`[Firebase] Rata-rata jam ${new Date(hourSec * 1000).toLocaleTimeString('id-ID')} (${st.count} sampel) tersimpan.`);

      console.log(`[Telemetri Sync] 1 Section (Vertical Garden): Tanah Rata-rata: ${avgSoil.toFixed(1)}% | Suhu: ${suhu}°C | RH: ${rh}% | Pompa: ${isPumpOn ? 'ON' : 'OFF'}`);
    } catch (parseErr) {
      console.error('[MQTT] Gagal parse JSON telemetri:', parseErr.message);
    }
  }
});

// --------------------------- ARAH 2: FIREBASE -> EMQX -> ESP32 --------------
// Memantau perubahan perintah dari aplikasi mobile Flutter
const startTime = Date.now();

if (commandsRef) {
  // 1. Perintah Pompa
  commandsRef.child('pump').on('value', (snapshot) => {
    const cmd = snapshot.val();
    if (!cmd || !cmd.ts || cmd.ts < startTime) return;

    console.log('[Firebase -> MQTT] Perintah Pompa diterima:', cmd);

    if (cmd.auto === true) {
      kirimPerintahMqtt('mode auto');
    } else if (cmd.on === true) {
      // 1. Ambil alih sistem ke MODE MANUAL agar aplikasi memegang kendali penuh
      kirimPerintahMqtt('mode manual');
      const sec = (cmd.section !== undefined && cmd.section !== null) ? (cmd.section + 1) : 1;
      const durSec = cmd.durationMin ? cmd.durationMin * 60 : 30;

      // Jeda 300ms memastikan ESP32 sudah berganti ke mode manual sebelum menyalakan pompa
      setTimeout(() => {
        if (durSec <= 30) {
          kirimPerintahMqtt(`pulse ${sec} ${durSec}`);
        } else {
          kirimPerintahMqtt(`pump ${sec} on`);
        }
      }, 300);
    } else if (cmd.on === false) {
      kirimPerintahMqtt('pump 1 off');
      kirimPerintahMqtt('pump 2 off');
      // Kembalikan ke mode otomatis setelah selesai penyiraman
      setTimeout(() => {
        kirimPerintahMqtt('mode auto');
      }, 300);
    }
  });

  // 2. Perintah Kipas
  commandsRef.child('fan').on('value', (snapshot) => {
    const cmd = snapshot.val();
    if (!cmd || !cmd.ts || cmd.ts < startTime) return;

    console.log('[Firebase -> MQTT] Perintah Kipas diterima:', cmd);

    if (cmd.auto === true) {
      kirimPerintahMqtt('mode auto');
    } else if (cmd.on === true) {
      kirimPerintahMqtt('mode manual');
      kirimPerintahMqtt('fan 100');
    } else if (cmd.on === false) {
      kirimPerintahMqtt('fan 0');
    }
  });

  // 3. Perintah Khusus / Sistem (Uji Relai, Reset Refill, Reset Dosing)
  commandsRef.child('system').on('value', (snapshot) => {
    const cmd = snapshot.val();
    if (!cmd || !cmd.cmd) return;

    console.log(`[Firebase -> MQTT] Perintah Sistem: ${cmd.cmd}`);
    kirimPerintahMqtt(cmd.cmd);
  });
}

function kirimPerintahMqtt(teksPerintah) {
  if (!client.connected) {
    console.error(`[MQTT] Gagal kirim perintah "${teksPerintah}": Broker tidak terhubung.`);
    return;
  }
  // Kontrak IoT: teks perintah maksimal 39 karakter, QoS 1
  client.publish(TOPIC_PERINTAH, teksPerintah, { qos: 1 }, (err) => {
    if (err) {
      console.error(`[MQTT] Gagal publish ke ${TOPIC_PERINTAH}:`, err.message);
    } else {
      console.log(`[MQTT] Berhasil publish perintah: "${teksPerintah}" -> ${TOPIC_PERINTAH}`);
    }
  });
}

// --------------------------- GRACEFUL SHUTDOWN -------------------------------
process.on('SIGINT', () => {
  console.log('\n[Bridge] Mematikan jembatan komunikasi...');
  if (statusRef) {
    statusRef.child('bridgeOnline').set(false);
  }
  client.end(false, () => {
    console.log('[MQTT] Terputus.');
    process.exit(0);
  });
});
