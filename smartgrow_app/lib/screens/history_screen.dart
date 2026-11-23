import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../models.dart';
import '../services/device_repository.dart';
import '../theme.dart';
import '../widgets/charts.dart';
import '../widgets/common.dart';

class HistoryScreen extends StatefulWidget {
  const HistoryScreen({super.key, required this.repo, required this.onBack});
  final DeviceRepository repo;
  final VoidCallback onBack;

  @override
  State<HistoryScreen> createState() => _HistoryScreenState();
}

class _HistoryScreenState extends State<HistoryScreen> {
  int _section = 0;
  HistoryRange _range = HistoryRange.daily;
  Metric _metric = Metric.temp;
  int? _sel;
  late Future<List<HistoryPoint>> _data;

  @override
  void initState() {
    super.initState();
    _load();
  }

  void _load() {
    _sel = null;
    _data = widget.repo.history(_section, _range);
  }

  Future<void> _copyCsv(List<HistoryPoint> d) async {
    final b = StringBuffer('waktu,suhu_c,kelembapan_udara,kelembapan_tanah,ph,tds_ppm\n');
    for (final r in d) {
      if (r.temp == 0 && r.soil == 0 && r.ph == 0) continue; // lewati jam tanpa data
      b.writeln([
        r.full.replaceAll(',', ''),
        r.temp.toStringAsFixed(1),
        r.hum.toStringAsFixed(0),
        r.soil.toStringAsFixed(0),
        r.ph.toStringAsFixed(2),
        r.tds.toStringAsFixed(0),
      ].join(','));
    }
    await Clipboard.setData(ClipboardData(text: b.toString()));
    if (mounted) showToast(context, 'Data CSV berhasil disalin ke clipboard');
  }

  void _showAllHistoryModal(List<HistoryPoint> data) {
    showModalBottomSheet(
      context: context,
      isScrollControlled: true,
      shape: const RoundedRectangleBorder(borderRadius: BorderRadius.vertical(top: Radius.circular(24))),
      builder: (ctx) => DraggableScrollableSheet(
        initialChildSize: 0.75,
        maxChildSize: 0.95,
        minChildSize: 0.5,
        expand: false,
        builder: (context, scrollCtrl) => Padding(
          padding: const EdgeInsets.all(18),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Center(
                child: Container(
                  width: 40,
                  height: 4,
                  decoration: BoxDecoration(color: C.line, borderRadius: BorderRadius.circular(2)),
                ),
              ),
              const SizedBox(height: 12),
              Row(
                mainAxisAlignment: MainAxisAlignment.spaceBetween,
                children: [
                  Text(
                    'Riwayat Lengkap (${_range.label} - Rata-Rata Sensor)',
                    style: const TextStyle(fontWeight: FontWeight.w800, fontSize: 16),
                  ),
                  IconButton(
                    icon: const Icon(Icons.copy_rounded, size: 20, color: C.g1),
                    tooltip: 'Salin CSV',
                    onPressed: () {
                      Navigator.pop(ctx);
                      _copyCsv(data);
                    },
                  ),
                ],
              ),
              const Divider(color: C.line),
              Expanded(
                child: ListView.separated(
                  controller: scrollCtrl,
                  itemCount: data.length,
                  separatorBuilder: (_, _) => const Divider(color: C.line, height: 1),
                  itemBuilder: (context, idx) {
                    final item = data.reversed.toList()[idx];
                    final hasData = item.temp > 0 || item.soil > 0 || item.ph > 0;
                    return Padding(
                      padding: const EdgeInsets.symmetric(vertical: 8),
                      child: Row(
                        children: [
                          Expanded(
                            flex: 3,
                            child: Column(
                              crossAxisAlignment: CrossAxisAlignment.start,
                              children: [
                                Text(item.full, style: const TextStyle(fontWeight: FontWeight.w700, fontSize: 13)),
                                Text(
                                  hasData
                                      ? 'Suhu ${fmt(item.temp)}°C · RH ${item.hum.round()}%'
                                      : 'Tidak ada data tercatat',
                                  style: const TextStyle(color: C.muted, fontSize: 11.5),
                                ),
                              ],
                            ),
                          ),
                          Expanded(
                            flex: 2,
                            child: Column(
                              crossAxisAlignment: CrossAxisAlignment.end,
                              children: [
                                if (hasData) ...[
                                  Text('pH ${fmt(item.ph, 2)} · ${item.tds.round()} ppm', style: const TextStyle(fontWeight: FontWeight.w600, fontSize: 12)),
                                  Text('Tanah ${item.soil.round()}%', style: TextStyle(color: soilStatus(item.soil).fg, fontWeight: FontWeight.w700, fontSize: 11.5)),
                                ] else ...[
                                  const Text('--', style: TextStyle(color: C.muted, fontWeight: FontWeight.w600, fontSize: 12)),
                                ],
                              ],
                            ),
                          ),
                        ],
                      ),
                    );
                  },
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    return FutureBuilder<List<HistoryPoint>>(
      future: _data,
      builder: (context, snap) {
        final data = snap.data;
        final repo = widget.repo;
        final secs = repo.sections;
        final safeSection = (secs.isNotEmpty && _section >= secs.length) ? 0 : _section;

        return RefreshIndicator(
          color: C.g1,
          backgroundColor: Colors.white,
          onRefresh: () async {
            await widget.repo.refresh();
            if (mounted) {
              setState(() {
                _load();
              });
            }
          },
          child: ListView(
            physics: const AlwaysScrollableScrollPhysics(),
            padding: const EdgeInsets.only(bottom: 110),
            children: [
              GreenHeader(
              title: 'Riwayat Data',
              subtitle: 'Rata-Rata Sensor Tanaman',
              leading: HeaderButton(Icons.chevron_left, onTap: widget.onBack, tooltip: 'Kembali'),
              trailing: HeaderButton(
                Icons.file_download_outlined,
                onTap: () => data == null ? null : _copyCsv(data),
                tooltip: 'Salin data CSV',
              ),
              bottom: ChipRow<HistoryRange>(
                items: HistoryRange.values,
                labelOf: (r) => r.label,
                value: _range,
                onHeader: true,
                onChanged: (r) => setState(() {
                  _range = r;
                  _load();
                }),
              ),
            ),
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 14, 16, 0),
              child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                if (secs.length > 1) ...[
                  ChipRow<int>(
                    items: List.generate(secs.length, (k) => k),
                    labelOf: (k) => repo.getSectionName(k),
                    value: safeSection,
                    onChanged: (k) => setState(() {
                      _section = k;
                      _load();
                    }),
                  ),
                  const SizedBox(height: 14),
                ],
                if (snap.connectionState != ConnectionState.done)
                  const Padding(padding: EdgeInsets.all(48), child: Center(child: CircularProgressIndicator()))
                else if (snap.hasError || data == null || data.isEmpty)
                  const AppCard(
                    child: Padding(
                      padding: EdgeInsets.all(24),
                      child: Center(child: Text('Belum ada data riwayat untuk rentang ini', style: TextStyle(color: C.muted))),
                    ),
                  )
                else
                  ..._content(data),
              ]),
            ),
          ],
        ),
      );
    },
  );
}

  List<Widget> _content(List<HistoryPoint> data) {
    final vals = data.map(_metric.of).toList();
    final sel = (_sel ?? vals.length - 1).clamp(0, vals.length - 1).toInt();
    final validVals = vals.where((x) => x > 0).toList();
    final avg = validVals.isEmpty ? 0.0 : validVals.reduce((a, b) => a + b) / validVals.length;
    final hi = validVals.isEmpty ? 0.0 : validVals.reduce((a, b) => a > b ? a : b);
    final lo = validVals.isEmpty ? 0.0 : validVals.reduce((a, b) => a < b ? a : b);
    final d = _metric.decimals;
    final unit = _metric.unit.trim();
    final withData = data.where((r) => r.temp > 0 || r.soil > 0 || r.ph > 0).toList();
    final recent = (withData.isNotEmpty ? withData : data).reversed.take(6).toList();

    Widget stat(String label, double v, [Color? color]) => Expanded(
          child: AppCard(
            padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
            child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
              Text(label, style: const TextStyle(color: C.muted, fontSize: 11)),
              Text(fmt(v, d), style: TextStyle(fontSize: 18, fontWeight: FontWeight.w800, color: color)),
            ]),
          ),
        );

    return [
      Row(children: [
        stat('Rata-rata', avg),
        const SizedBox(width: 8),
        stat('Tertinggi', hi, C.bad),
        const SizedBox(width: 8),
        stat('Terendah', lo, C.blue),
      ]),
      const SizedBox(height: 14),
      AppCard(
        child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [
            Flexible(
              child: Text(
                '${_metric.label} ${_range == HistoryRange.daily ? 'per jam' : 'per hari'}${unit.isEmpty ? '' : ' ($unit)'}',
                style: const TextStyle(fontSize: 15, fontWeight: FontWeight.w700),
              ),
            ),
            Text(_range.span, style: const TextStyle(color: C.muted, fontSize: 11.5)),
          ]),
          const SizedBox(height: 10),
          ChipRow<Metric>(
            items: Metric.values,
            labelOf: (m) => m.label,
            value: _metric,
            onChanged: (m) => setState(() => _metric = m),
          ),
          const SizedBox(height: 8),
          BarChart(
            values: vals,
            labels: data.map((e) => e.label).toList(),
            selected: sel,
            metric: _metric,
            onSelect: (i) => setState(() => _sel = i),
          ),
          const SizedBox(height: 6),
          Center(
            child: Container(
              padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 4),
              decoration: BoxDecoration(color: C.soft, borderRadius: BorderRadius.circular(8)),
              child: Text(
                '${data[sel].full} : ${fmt(vals[sel], d)} $unit',
                style: const TextStyle(color: C.fg, fontSize: 12, fontWeight: FontWeight.w700),
              ),
            ),
          ),
        ]),
      ),
      const SizedBox(height: 14),
      AppCard(
        child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          SectionTitle(
            'Data terbaru',
            action: 'Lihat semua (${data.length})',
            onAction: () => _showAllHistoryModal(data),
          ),
          const SizedBox(height: 4),
          for (var k = 0; k < recent.length; k++) _record(recent[k], k == 0),
        ]),
      ),
    ];
  }

  Widget _record(HistoryPoint r, bool first) {
    final hasData = r.temp > 0 || r.soil > 0 || r.ph > 0;
    final st = soilStatus(r.soil);
    return Container(
      padding: const EdgeInsets.symmetric(vertical: 10),
      decoration: BoxDecoration(border: first ? null : const Border(top: BorderSide(color: C.line))),
      child: Row(children: [
        IconBox(Icons.thermostat, fg: hasData ? C.bad : C.muted, bg: hasData ? C.badBg : C.card, size: 32),
        const SizedBox(width: 10),
        Expanded(
          child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
            Text(r.full, style: const TextStyle(fontWeight: FontWeight.w700)),
            Text(
              hasData
                  ? 'Suhu ${r.temp.round()}°C · Tanah ${r.soil.round()}% · pH ${fmt(r.ph, 2)}'
                  : 'Tidak ada data tercatat',
              style: const TextStyle(color: C.muted, fontSize: 11.5),
            ),
          ]),
        ),
        if (hasData)
          StatusBadge(st.label, fg: st.fg, bg: st.bg)
        else
          const StatusBadge('Kosong', fg: C.muted, bg: C.soft),
      ]),
    );
  }
}
