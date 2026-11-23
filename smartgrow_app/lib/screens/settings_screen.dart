import 'package:flutter/material.dart';

import '../config.dart';
import '../services/device_repository.dart';
import '../services/simulated_repository.dart';
import '../theme.dart';
import '../widgets/common.dart';

class SettingsScreen extends StatelessWidget {
  const SettingsScreen({
    super.key,
    required this.repo,
    required this.userName,
    required this.onLogout,
  });

  final DeviceRepository repo;
  final String userName;
  final VoidCallback onLogout;

  void _showAboutDialog(BuildContext context) {
    showDialog(
      context: context,
      builder: (ctx) => AlertDialog(
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(20)),
        title: Row(
          children: [
            Container(
              padding: const EdgeInsets.all(8),
              decoration: const BoxDecoration(color: C.okBg, shape: BoxShape.circle),
              child: const Icon(Icons.school_rounded, color: C.g1, size: 24),
            ),
            const SizedBox(width: 10),
            const Expanded(
              child: Text('Tentang Tugas Akhir', style: TextStyle(fontWeight: FontWeight.w800, fontSize: 17)),
            ),
          ],
        ),
        content: const SingleChildScrollView(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            mainAxisSize: MainAxisSize.min,
            children: [
              Text(
                'RANCANG BANGUN ARSITEKTUR IOT DAN DASHBOARD MONITORING REAL-TIME UNTUK INTEGRASI SISTEM KENDALI VERTICAL GARDEN',
                style: TextStyle(fontWeight: FontWeight.w700, fontSize: 13, height: 1.35),
              ),
              SizedBox(height: 12),
              Text('Penulis: Pandya Arsa Bisma', style: TextStyle(fontWeight: FontWeight.w600, fontSize: 13)),
              Text('NIM: 21060122140169', style: TextStyle(color: C.muted, fontSize: 12)),
              Text('Program Studi: Sarjana Teknik Elektro', style: TextStyle(color: C.muted, fontSize: 12)),
              Text('Universitas: Universitas Diponegoro Semarang (2026)', style: TextStyle(color: C.muted, fontSize: 12)),
              SizedBox(height: 10),
              Divider(color: C.line),
              SizedBox(height: 8),
              Text('Dosen Pembimbing:', style: TextStyle(fontWeight: FontWeight.w600, fontSize: 12.5)),
              Text('1. Prof. Dr. Wahyudi, S.T., M.T.', style: TextStyle(fontSize: 12, color: C.fg)),
              Text('2. Ir. M. Arfan S.Kom., M.Eng.', style: TextStyle(fontSize: 12, color: C.fg)),
              SizedBox(height: 10),
              Text('Teknologi:', style: TextStyle(fontWeight: FontWeight.w600, fontSize: 12.5)),
              Text('• Flutter & FlutterFire', style: TextStyle(fontSize: 12, color: C.muted)),
              Text('• ESP32 DevKit V4 & FreeRTOS Dual-Core', style: TextStyle(fontSize: 12, color: C.muted)),
              Text('• MQTT over TLS (EMQX Cloud Serverless QoS 1)', style: TextStyle(fontSize: 12, color: C.muted)),
              Text('• Firebase Realtime Database & Authentication', style: TextStyle(fontSize: 12, color: C.muted)),
            ],
          ),
        ),
        actions: [
          ElevatedButton(
            style: ElevatedButton.styleFrom(
              backgroundColor: C.g1,
              foregroundColor: Colors.white,
              shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(12)),
            ),
            onPressed: () => Navigator.pop(ctx),
            child: const Text('Tutup'),
          ),
        ],
      ),
    );
  }

  void _confirmLogout(BuildContext context) {
    showDialog(
      context: context,
      builder: (ctx) => AlertDialog(
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(20)),
        title: const Text('Konfirmasi Keluar', style: TextStyle(fontWeight: FontWeight.w700)),
        content: const Text('Apakah Anda yakin ingin keluar dari akun ini?'),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(ctx),
            child: const Text('Batal', style: TextStyle(color: C.muted)),
          ),
          ElevatedButton(
            style: ElevatedButton.styleFrom(
              backgroundColor: C.bad,
              foregroundColor: Colors.white,
              shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(12)),
            ),
            onPressed: () {
              Navigator.pop(ctx);
              onLogout();
            },
            child: const Text('Keluar'),
          ),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final sim = repo is SimulatedDeviceRepository ? repo as SimulatedDeviceRepository : null;
    return RefreshIndicator(
      color: C.g1,
      backgroundColor: Colors.white,
      onRefresh: () async {
        await repo.refresh();
      },
      child: ListView(
        physics: const AlwaysScrollableScrollPhysics(),
        padding: const EdgeInsets.only(bottom: 110),
        children: [
          GreenHeader(
          title: 'Setelan',
          subtitle: '$userName · pengguna terautentikasi',
          leading: Container(
            width: 42,
            height: 42,
            decoration: const BoxDecoration(color: C.onHeader, shape: BoxShape.circle),
            child: const Icon(Icons.person_outline, color: Colors.white),
          ),
        ),
        Padding(
          padding: const EdgeInsets.fromLTRB(16, 14, 16, 0),
          child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
            AppCard(
              child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                const Text('Perangkat & Koneksi', style: TextStyle(fontSize: 15, fontWeight: FontWeight.w700)),
                if (sim != null) ...[
                  _switch('Simulasi Koneksi Perangkat', 'Matikan untuk menguji pesan gagal saat koneksi terputus.', sim.online, sim.setOnline),
                  _switch('Mode Demo Cepat', 'Penyiraman berjalan 10× lebih cepat dari durasi yang dipilih.', sim.fastDemo, sim.setFastDemo),
                ],
                _row('ID Perangkat', '${AppConfig.deviceId} (ESP32 DevKit V4)'),
                _row('Firmware', 'SG-1.3 (Kontrak Data IoT Non-blocking)'),
                _row('Sumber Data', sim != null ? 'Simulasi Lokal (Demo Mandiri)' : 'Firebase Realtime Database (Live Cloud)'),
                _row('Broker MQTT', 'EMQX Cloud Serverless (o211117d.ala.asia-southeast1.emqxsl.com)'),
              ]),
            ),
            const SizedBox(height: 14),
            AppCard(
              child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                const Text('Alur Arsitektur IoT Tiga Lapisan', style: TextStyle(fontSize: 15, fontWeight: FontWeight.w700)),
                const SizedBox(height: 10),
                Wrap(spacing: 6, runSpacing: 6, crossAxisAlignment: WrapCrossAlignment.center, children: [
                  for (final (i, t) in ['Perception (Sensor/Aktuator)', 'Network (ESP32 + MQTT)', 'Cloud (Firebase RTDB)', 'Application (Flutter)'].indexed) ...[
                    if (i > 0) const Icon(Icons.arrow_downward_rounded, size: 16, color: C.muted),
                    Container(
                      padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 6),
                      decoration: BoxDecoration(color: C.soft, borderRadius: BorderRadius.circular(10)),
                      child: Text(t, style: const TextStyle(fontSize: 12, fontWeight: FontWeight.w600)),
                    ),
                  ],
                ]),
              ]),
            ),
            const SizedBox(height: 14),
            _button('Informasi Proyek & Tugas Akhir', C.soft, C.fg, () => _showAboutDialog(context)),
            const SizedBox(height: 10),
            _button('Hapus Riwayat Log Kendali', C.soft, C.fg, () async {
              await repo.clearLogs();
              if (context.mounted) showToast(context, 'Riwayat log berhasil dibersihkan');
            }),
            const SizedBox(height: 10),
            _button('Keluar dari Akun', C.badBg, C.bad, () => _confirmLogout(context)),
            const SizedBox(height: 14),
            const Center(child: Text('SmartGrow v1.0 · Universitas Diponegoro 2026', style: TextStyle(color: C.muted, fontSize: 11.5))),
          ]),
        ),
      ],
    ),
  );
}

  Widget _switch(String title, String desc, bool value, ValueChanged<bool> onChanged) => Padding(
        padding: const EdgeInsets.only(top: 8),
        child: Row(children: [
          Expanded(
            child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
              Text(title, style: const TextStyle(fontWeight: FontWeight.w700)),
              Text(desc, style: const TextStyle(color: C.muted, fontSize: 11.5)),
            ]),
          ),
          Switch(
            value: value,
            activeThumbColor: Colors.white,
            activeTrackColor: C.g2,
            onChanged: onChanged,
          ),
        ]),
      );

  Widget _row(String title, String value) => Padding(
        padding: const EdgeInsets.only(top: 10),
        child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
          Text(title, style: const TextStyle(fontWeight: FontWeight.w700)),
          Text(value, style: const TextStyle(color: C.muted, fontSize: 11.5)),
        ]),
      );

  Widget _button(String text, Color bg, Color fg, VoidCallback onTap) => Material(
        color: bg,
        borderRadius: BorderRadius.circular(14),
        child: InkWell(
          borderRadius: BorderRadius.circular(14),
          onTap: onTap,
          child: SizedBox(height: 50, child: Center(child: Text(text, style: TextStyle(color: fg, fontWeight: FontWeight.w700, fontSize: 15)))),
        ),
      );
}
