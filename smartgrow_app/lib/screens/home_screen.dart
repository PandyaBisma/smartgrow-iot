import 'package:flutter/material.dart';

import '../config.dart';
import '../models.dart';
import '../services/device_repository.dart';
import '../theme.dart';
import '../widgets/common.dart';

String _greeting() {
  final h = DateTime.now().hour;
  if (h < 11) return 'Selamat pagi';
  if (h < 15) return 'Selamat siang';
  if (h < 18) return 'Selamat sore';
  return 'Selamat malam';
}

class HomeScreen extends StatelessWidget {
  const HomeScreen({
    super.key,
    required this.repo,
    required this.userName,
    required this.onLogout,
    required this.onOpenSection,
    required this.onNavigate,
  });

  final DeviceRepository repo;
  final String userName;
  final VoidCallback onLogout;
  final ValueChanged<int> onOpenSection;
  final ValueChanged<int> onNavigate; // indeks tab: 1 real-time, 2 kendali, 3 riwayat

  static const _tileCardHeight = 100.0;
  static const _overlap = 38.0;

  void _confirmLogout(BuildContext context) {
    showDialog(
      context: context,
      builder: (ctx) => AlertDialog(
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(20)),
        title: const Text('Konfirmasi Keluar', style: TextStyle(fontWeight: FontWeight.w700)),
        content: const Text('Apakah Anda yakin ingin keluar dari aplikasi SmartGrow?'),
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

  void _showSystemDiagnostics(BuildContext context, bool online) {
    showModalBottomSheet(
      context: context,
      shape: const RoundedRectangleBorder(borderRadius: BorderRadius.vertical(top: Radius.circular(24))),
      builder: (ctx) => SafeArea(
        child: Padding(
          padding: const EdgeInsets.all(20),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Row(
                mainAxisAlignment: MainAxisAlignment.spaceBetween,
                children: [
                  const Text('Diagnostik Sistem IoT', style: TextStyle(fontSize: 18, fontWeight: FontWeight.w800)),
                  IconButton(icon: const Icon(Icons.close), onPressed: () => Navigator.pop(ctx)),
                ],
              ),
              const SizedBox(height: 12),
              _diagRow(
                'Status Perangkat',
                online ? 'Online & Terhubung' : 'Terputus (Offline)',
                online ? C.ok : C.bad,
              ),
              _diagRow('Mikrokontroler', 'ESP32 DevKit V4 (Wi-Fi 802.11 2.4GHz)', C.fg),
              _diagRow('Protokol Jaringan', 'MQTT over TLS 8883 (QoS 1 Non-Blocking)', C.fg),
              _diagRow('MQTT Broker', 'EMQX Cloud Serverless', C.blue),
              _diagRow('Cloud Database', 'Firebase Realtime Database (Two-way Sync)', C.g1),
              _diagRow('ID Perangkat', AppConfig.deviceId, C.muted),
              const SizedBox(height: 16),
              ElevatedButton.icon(
                style: ElevatedButton.styleFrom(
                  backgroundColor: C.g1,
                  foregroundColor: Colors.white,
                  shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(14)),
                  padding: const EdgeInsets.symmetric(vertical: 12),
                ),
                icon: const Icon(Icons.sensors_rounded, size: 20),
                label: const Text('Buka Monitoring Real-Time'),
                onPressed: () {
                  Navigator.pop(ctx);
                  onNavigate(1);
                },
              ),
            ],
          ),
        ),
      ),
    );
  }

  Widget _diagRow(String label, String value, Color color) {
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 6),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SizedBox(width: 130, child: Text(label, style: const TextStyle(color: C.muted, fontSize: 13))),
          Expanded(child: Text(value, style: TextStyle(color: color, fontWeight: FontWeight.w700, fontSize: 13))),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final secs = repo.sections;
    double avg(double Function(SectionData) f) =>
        secs.isEmpty ? 0 : secs.map(f).reduce((a, b) => a + b) / secs.length;
    final online = repo.online;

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
          Stack(clipBehavior: Clip.none, children: [
          GreenHeader(
            eyebrow: _greeting(),
            title: 'Halo, $userName',
            leading: Container(
              width: 42,
              height: 42,
              decoration: const BoxDecoration(color: C.onHeader, shape: BoxShape.circle),
              child: const Icon(Icons.person_outline, color: Colors.white),
            ),
            trailing: HeaderButton(Icons.logout_rounded, onTap: () => _confirmLogout(context), tooltip: 'Keluar'),
            bottomPad: 54,
            bottom: Wrap(spacing: 8, runSpacing: 6, children: [
              HeaderPill(
                online ? 'Sistem terhubung' : 'Perangkat terputus',
                dot: online ? C.lime : const Color(0xFFFF8F86),
                onTap: () => _showSystemDiagnostics(context, online),
              ),
              HeaderPill(
                'Pompa ${online && repo.pump.on ? 'HIDUP' : 'MATI'}',
                onTap: () => onNavigate(2),
              ),
              HeaderPill(
                'Kipas ${online && repo.fan.on ? 'HIDUP' : 'MATI'}',
                onTap: () => onNavigate(2),
              ),
            ]),
          ),
          Positioned(
            left: 16,
            right: 16,
            bottom: -(_tileCardHeight - _overlap),
            child: SizedBox(
              height: _tileCardHeight,
              child: AppCard(
                padding: const EdgeInsets.all(8),
                child: Row(children: [
                  Expanded(
                    child: MetricTile(
                      icon: Icons.thermostat,
                      value: (!online || secs.isEmpty) ? '--' : '${fmt(avg((s) => s.temp))}°C',
                      label: 'Suhu',
                      fg: C.bad,
                      bg: C.badBg,
                      onTap: () => onNavigate(1),
                    ),
                  ),
                  const SizedBox(width: 8),
                  Expanded(
                    child: MetricTile(
                      icon: Icons.water_drop_outlined,
                      value: (!online || secs.isEmpty) ? '--' : '${avg((s) => s.hum).round()}%',
                      label: 'Lembap',
                      fg: C.blue,
                      bg: C.blueBg,
                      onTap: () => onNavigate(1),
                    ),
                  ),
                  const SizedBox(width: 8),
                  Expanded(
                    child: MetricTile(
                      icon: Icons.spa_outlined,
                      value: (!online || secs.isEmpty) ? '--' : '${avg((s) => s.soil).round()}%',
                      label: 'Tanah',
                      fg: C.ok,
                      bg: C.okBg,
                      onTap: () => onNavigate(1),
                    ),
                  ),
                ]),
              ),
            ),
          ),
        ]),
        const SizedBox(height: _tileCardHeight - _overlap + 14),
        Padding(
          padding: const EdgeInsets.symmetric(horizontal: 16),
          child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
            SectionTitle(
              'Status Media Tanam (Rata-Rata)',
              action: (online && secs.isNotEmpty) ? 'Detail Real-Time' : null,
              onAction: (online && secs.isNotEmpty) ? () => onNavigate(1) : null,
            ),
            const SizedBox(height: 10),
            if (!online || secs.isEmpty)
              AppCard(
                padding: const EdgeInsets.symmetric(vertical: 24, horizontal: 16),
                child: Column(
                  children: [
                    Icon(Icons.sensors_off_rounded, size: 40, color: C.muted.withOpacity(0.6)),
                    const SizedBox(height: 10),
                    const Text('Belum ada data sensor terhubung', style: TextStyle(fontWeight: FontWeight.w700, fontSize: 14)),
                    const SizedBox(height: 4),
                    const Text(
                      'Data rata-rata sensor akan otomatis muncul saat modul ESP32 aktif mengirim telemetri.',
                      textAlign: TextAlign.center,
                      style: TextStyle(color: C.muted, fontSize: 12),
                    ),
                  ],
                ),
              )
            else
              _SectionCard(
                index: 0,
                name: repo.getSectionName(0),
                data: secs[0],
                onTap: () => onOpenSection(0),
              ),
            const SizedBox(height: 14),
            _QuickLink(icon: Icons.water_drop_rounded, label: 'Penyiraman Tanaman', fg: C.blue, bg: C.blueBg, onTap: () => onNavigate(2)),
            const SizedBox(height: 10),
            _QuickLink(icon: Icons.history_rounded, label: 'Riwayat & Analisis Data', fg: C.ok, bg: C.okBg, onTap: () => onNavigate(3)),
          ]),
        ),
      ],
    ),
  );
}
}

class _SectionCard extends StatelessWidget {
  const _SectionCard({required this.index, required this.name, required this.data, required this.onTap});
  final int index;
  final String name;
  final SectionData data;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final st = soilStatus(data.soil);
    return AppCard(
      onTap: onTap,
      padding: const EdgeInsets.all(16),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [
            Row(children: [
              IconBox(st.label == 'Kering' ? Icons.warning_amber_rounded : Icons.spa_rounded, fg: st.fg, bg: st.bg),
              const SizedBox(width: 12),
              Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
                Text(name, style: const TextStyle(fontWeight: FontWeight.w800, fontSize: 16)),
                const Text('Rata-Rata Sensor Tanah (Soil 1–3)', style: TextStyle(color: C.muted, fontSize: 11.5)),
              ]),
            ]),
            StatusBadge(st.label, fg: st.fg, bg: st.bg, large: true),
          ]),
          const SizedBox(height: 14),
          Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [
            Text('Kelembapan: ${data.soil.round()}%', style: const TextStyle(fontWeight: FontWeight.w700, fontSize: 13.5)),
            Text('${fmt(data.temp)}°C · ${data.hum.round()}% RH', style: const TextStyle(color: C.muted, fontSize: 12)),
          ]),
          const SizedBox(height: 8),
          ClipRRect(
            borderRadius: BorderRadius.circular(9),
            child: LinearProgressIndicator(
              value: (data.soil / 100).clamp(0.0, 1.0).toDouble(),
              minHeight: 7,
              backgroundColor: C.soft,
              color: st.bar,
            ),
          ),
        ],
      ),
    );
  }
}

class _QuickLink extends StatelessWidget {
  const _QuickLink({required this.icon, required this.label, required this.fg, required this.bg, required this.onTap});
  final IconData icon;
  final String label;
  final Color fg, bg;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) => AppCard(
        onTap: onTap,
        padding: const EdgeInsets.all(12),
        child: Row(children: [
          IconBox(icon, fg: fg, bg: bg),
          const SizedBox(width: 10),
          Expanded(child: Text(label, style: const TextStyle(fontWeight: FontWeight.w600))),
          const Icon(Icons.chevron_right, color: C.muted),
        ]),
      );
}
