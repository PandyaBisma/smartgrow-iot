import 'package:flutter/material.dart';
import 'package:intl/intl.dart';

import '../models.dart';
import '../services/device_repository.dart';
import '../theme.dart';
import '../widgets/charts.dart';
import '../widgets/common.dart';

class RealtimeScreen extends StatefulWidget {
  const RealtimeScreen({
    super.key,
    required this.repo,
    required this.section,
    required this.onSection,
    required this.onBack,
  });

  final DeviceRepository repo;
  final int section;
  final ValueChanged<int> onSection;
  final VoidCallback onBack;

  @override
  State<RealtimeScreen> createState() => _RealtimeScreenState();
}

class _RealtimeScreenState extends State<RealtimeScreen> {
  late Future<List<HistoryPoint>> _hist;

  @override
  void initState() {
    super.initState();
    _hist = widget.repo.history(widget.section, HistoryRange.daily);
  }

  @override
  void didUpdateWidget(RealtimeScreen old) {
    super.didUpdateWidget(old);
    if (old.section != widget.section) {
      _hist = widget.repo.history(widget.section, HistoryRange.daily);
    }
  }

  void _showParamInfo(String title, String val, String range, String sensor, String desc, Color color) {
    showDialog(
      context: context,
      builder: (ctx) => AlertDialog(
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(20)),
        title: Row(
          children: [
            Container(
              padding: const EdgeInsets.all(8),
              decoration: BoxDecoration(color: color.withOpacity(0.15), shape: BoxShape.circle),
              child: Icon(Icons.info_outline, color: color, size: 22),
            ),
            const SizedBox(width: 10),
            Expanded(child: Text(title, style: const TextStyle(fontWeight: FontWeight.w700, fontSize: 17))),
          ],
        ),
        content: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text('Nilai Saat Ini: $val', style: TextStyle(fontSize: 16, fontWeight: FontWeight.w800, color: color)),
            const SizedBox(height: 6),
            Text('Rentang Optimal: $range', style: const TextStyle(fontWeight: FontWeight.w600, fontSize: 13, color: C.fg)),
            const SizedBox(height: 6),
            Text('Sensor: $sensor', style: const TextStyle(color: C.muted, fontSize: 12.5)),
            const SizedBox(height: 10),
            Text(desc, style: const TextStyle(color: C.fg, fontSize: 13, height: 1.35)),
          ],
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

  @override
  Widget build(BuildContext context) {
    final repo = widget.repo;
    final secs = repo.sections;
    final online = repo.online;
    if (secs.isEmpty || !online) {
      return RefreshIndicator(
        color: C.g1,
        backgroundColor: Colors.white,
        onRefresh: () async {
          await widget.repo.refresh();
          if (mounted) setState(() {});
        },
        child: ListView(
          physics: const AlwaysScrollableScrollPhysics(),
          padding: const EdgeInsets.only(bottom: 110),
          children: [
            GreenHeader(
              title: 'Vertical Garden',
              subtitle: 'Monitoring Real-Time (Rata-Rata Sensor)',
              trailing: const HeaderPill('OFFLINE', dot: Color(0xFFFF8F86)),
              leading: HeaderButton(Icons.chevron_left, onTap: widget.onBack, tooltip: 'Kembali'),
            ),
            Padding(
              padding: const EdgeInsets.all(24),
              child: AppCard(
                padding: const EdgeInsets.all(24),
                child: Column(
                  children: [
                    const Icon(Icons.sensors_off_rounded, size: 48, color: C.muted),
                    const SizedBox(height: 12),
                    const Text('Perangkat Sedang Terputus (Offline)', style: TextStyle(fontWeight: FontWeight.w700, fontSize: 16)),
                    const SizedBox(height: 6),
                    const Text('Data sensor real-time tidak tersedia karena modul ESP32 sedang mati atau tidak mengirim telemetri. Tarik ke bawah untuk memuat ulang.',
                        textAlign: TextAlign.center, style: TextStyle(color: C.muted, fontSize: 13)),
                    const SizedBox(height: 16),
                    ElevatedButton(
                      onPressed: widget.onBack,
                      style: ElevatedButton.styleFrom(backgroundColor: C.g1, foregroundColor: Colors.white),
                      child: const Text('Kembali ke Beranda'),
                    ),
                  ],
                ),
              ),
            ),
          ],
        ),
      );
    }

    final safeIndex = widget.section >= secs.length ? 0 : widget.section;
    final s = secs[safeIndex];
    final secName = repo.getSectionName(safeIndex);
    final st = soilStatus(s.soil);
    final diff = s.soil - s.prevSoil;
    final trend = diff.abs() < 0.03 ? 'Stabil' : (diff > 0 ? 'Naik' : 'Turun');
    final ring = st.label == 'Kering' ? C.warn : (st.label == 'Basah' ? C.blue : C.g2);
    final last = repo.lastUpdate;

    return RefreshIndicator(
      color: C.g1,
      backgroundColor: Colors.white,
      onRefresh: () async {
        await widget.repo.refresh();
        if (mounted) {
          setState(() {
            _hist = widget.repo.history(widget.section, HistoryRange.daily);
          });
        }
      },
      child: ListView(
        physics: const AlwaysScrollableScrollPhysics(),
        padding: const EdgeInsets.only(bottom: 110),
        children: [
          GreenHeader(
          title: secName,
          subtitle: 'Monitoring Real-Time (Rata-Rata Sensor)',
          leading: HeaderButton(Icons.chevron_left, onTap: widget.onBack, tooltip: 'Kembali'),
          trailing: HeaderPill(online ? 'LIVE' : 'OFFLINE', dot: online ? C.lime : const Color(0xFFFF8F86)),
          bottom: secs.length > 1
              ? ChipRow<int>(
                  items: List.generate(secs.length, (k) => k),
                  labelOf: (k) => repo.getSectionName(k),
                  value: safeIndex,
                  onChanged: widget.onSection,
                  onHeader: true,
                )
              : null,
        ),
        Padding(
          padding: const EdgeInsets.fromLTRB(16, 14, 16, 0),
          child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
            AppCard(
              onTap: () => _showParamInfo(
                'Kelembapan Tanah (Rata-Rata)',
                '${s.soil.round()}%',
                '35% – 72% (Optimal)',
                'Capacitive Soil Moisture Sensor (Soil 1–3)',
                'Mengukur kadar air rata-rata dari 3 sensor kelembapan tanah pada sistem vertical garden. Nilai di bawah 35% memicu rekomendasi penyiraman otomatis melalui Logika Fuzzy.',
                ring,
              ),
              child: Row(children: [
                RingGauge(percent: s.soil, color: ring),
                const SizedBox(width: 14),
                Expanded(
                  child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
                    const Text('Kelembapan tanah', style: TextStyle(color: C.muted, fontSize: 11.5)),
                    const SizedBox(height: 2),
                    Wrap(crossAxisAlignment: WrapCrossAlignment.center, spacing: 8, children: [
                      Text(st.label == 'Normal' ? 'Optimal' : st.label, style: const TextStyle(fontSize: 19, fontWeight: FontWeight.w800)),
                      StatusBadge(trend, fg: st.fg, bg: st.bg),
                    ]),
                    const SizedBox(height: 6),
                    const Text('Terakhir update', style: TextStyle(color: C.muted, fontSize: 11.5)),
                    Text(
                      last.millisecondsSinceEpoch == 0 ? '--:--:--' : DateFormat('HH:mm:ss').format(last),
                      style: const TextStyle(fontWeight: FontWeight.w700, fontSize: 13),
                    ),
                    Text(DateFormat('EEEE, d MMM y', 'id_ID').format(last), style: const TextStyle(color: C.muted, fontSize: 11.5)),
                  ]),
                ),
              ]),
            ),
            const SizedBox(height: 14),
            GridView.count(
              crossAxisCount: 2,
              mainAxisSpacing: 10,
              crossAxisSpacing: 10,
              childAspectRatio: 1.5,
              shrinkWrap: true,
              physics: const NeverScrollableScrollPhysics(),
              children: [
                MetricTile(
                  icon: Icons.thermostat,
                  value: '${fmt(s.temp)}°C',
                  label: 'Suhu Udara',
                  fg: C.bad,
                  bg: C.badBg,
                  shadow: true,
                  onTap: () => _showParamInfo(
                    'Suhu Udara',
                    '${fmt(s.temp)}°C',
                    '20°C – 28°C',
                    'Sensor DHT22 (GPIO17 & GPIO16)',
                    'Suhu udara rata-rata di sekitar rak vertical garden. Kipas sirkulasi aktif otomatis bila suhu melebihi ambang batas.',
                    C.bad,
                  ),
                ),
                MetricTile(
                  icon: Icons.water_drop_outlined,
                  value: '${s.hum.round()}%',
                  label: 'Kelembapan Udara',
                  fg: C.blue,
                  bg: C.blueBg,
                  shadow: true,
                  onTap: () => _showParamInfo(
                    'Kelembapan Udara (RH)',
                    '${s.hum.round()}%',
                    '50% – 70%',
                    'Sensor DHT22 (GPIO17 & GPIO16)',
                    'Kelembapan relatif rata-rata lingkungan mikro untuk mencegah penguapan berlebihan.',
                    C.blue,
                  ),
                ),
                MetricTile(
                  icon: Icons.science_outlined,
                  value: fmt(s.ph, 2),
                  label: 'pH Larutan',
                  fg: C.ok,
                  bg: C.okBg,
                  shadow: true,
                  onTap: () => _showParamInfo(
                    'Derajat Keasaman (pH)',
                    fmt(s.ph, 2),
                    '5,5 – 6,5 (Zona Layak)',
                    'Modul Sensor pH Analog (ADS1115 A0)',
                    'Tingkat keasaman larutan tandon nutrisi vertical garden.',
                    C.ok,
                  ),
                ),
                MetricTile(
                  icon: Icons.opacity,
                  value: '${s.tds.round()} ppm',
                  label: 'TDS (Nutrisi)',
                  fg: C.blue,
                  bg: C.blueBg,
                  shadow: true,
                  onTap: () => _showParamInfo(
                    'Total Dissolved Solids (TDS)',
                    '${s.tds.round()} ppm',
                    '450 – 600 ppm (Zona Layak)',
                    'Modul Gravity Analog TDS (ADS1115 A1)',
                    'Konsentrasi kepekatan larutan nutrisi A & B dalam tandon.',
                    C.blue,
                  ),
                ),
              ],
            ),
            const SizedBox(height: 10),
            AppCard(
              onTap: () => _showParamInfo(
                'Status Kerja Aktuator',
                'Pompa: ${repo.pump.on ? "HIDUP" : "MATI"}, Kipas: ${repo.fan.on ? "HIDUP" : "MATI"}',
                'Relay 6 Ch (PCF8574) & MOSFET 2 Ch',
                'PCF8574 I2C & GPIO18/19',
                'Aktuator fisik dikendalikan oleh Logika Fuzzy ESP32, dengan perlindungan waktu otomatis 30 detik untuk pompa manual.',
                C.g1,
              ),
              padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
              child: Row(
                children: [
                  const IconBox(Icons.power_settings_new_rounded, fg: C.g1, bg: C.soft),
                  const SizedBox(width: 12),
                  const Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text('Status Aktuator', style: TextStyle(fontWeight: FontWeight.w700, fontSize: 13.5)),
                        Text('Relay PCF8574 & MOSFET', style: TextStyle(color: C.muted, fontSize: 11)),
                      ],
                    ),
                  ),
                  StatusBadge(
                    'Pompa ${repo.pump.on ? "ON" : "OFF"}',
                    fg: repo.pump.on ? C.ok : C.muted,
                    bg: repo.pump.on ? C.okBg : C.soft,
                  ),
                  const SizedBox(width: 8),
                  StatusBadge(
                    'Kipas ${repo.fan.on ? "ON" : "OFF"}',
                    fg: repo.fan.on ? C.ok : C.muted,
                    bg: repo.fan.on ? C.okBg : C.soft,
                  ),
                ],
              ),
            ),
            const SizedBox(height: 14),
            AppCard(
              child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                const SectionTitle('Suhu hari ini (24 Jam)'),
                const SizedBox(height: 6),
                FutureBuilder<List<HistoryPoint>>(
                  future: _hist,
                  builder: (context, snap) {
                    if (snap.connectionState != ConnectionState.done) {
                      return const SizedBox(height: 150, child: Center(child: CircularProgressIndicator(strokeWidth: 2)));
                    }
                    if (snap.hasError || (snap.data?.length ?? 0) < 2) {
                      return const SizedBox(height: 150, child: Center(child: Text('Belum ada data riwayat suhu', style: TextStyle(color: C.muted))));
                    }
                    final h = snap.data!;
                    final vals = [...h.take(h.length - 1).map((e) => e.temp), s.temp];
                    final labs = [...h.take(h.length - 1).map((e) => e.label), 'Kini'];
                    return LineChart(values: vals, labels: labs);
                  },
                ),
              ]),
            ),
          ]),
        ),
      ],
    ),
  );
}
}
