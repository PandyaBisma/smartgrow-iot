import 'dart:async';
import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:intl/intl.dart';

import '../models.dart';
import '../services/device_repository.dart';
import '../theme.dart';
import '../widgets/common.dart';

enum _FbType { info, ok, bad }

class ControlScreen extends StatefulWidget {
  const ControlScreen({super.key, required this.repo, required this.onBack});
  final DeviceRepository repo;
  final VoidCallback onBack;

  @override
  State<ControlScreen> createState() => _ControlScreenState();
}

class _ControlScreenState extends State<ControlScreen> with SingleTickerProviderStateMixin {
  int _section = 0;
  bool _isHolding = false;
  int _holdDuration = 0;
  Timer? _holdTimer;

  _FbType? _fbType;
  String _fbText = '';

  late final AnimationController _waveController;

  @override
  void initState() {
    super.initState();
    _waveController = AnimationController(
      vsync: this,
      duration: const Duration(seconds: 2),
    )..repeat();
  }

  @override
  void dispose() {
    _holdTimer?.cancel();
    _waveController.dispose();
    super.dispose();
  }

  void _startHold() {
    if (_isHolding) return;
    if (!widget.repo.online) {
      setState(() {
        _fbType = _FbType.bad;
        _fbText = 'Perangkat tidak terhubung. Periksa ESP32 / koneksi bridge.';
      });
      return;
    }

    setState(() {
      _isHolding = true;
      _holdDuration = 0;
      _fbType = _FbType.info;
      _fbText = 'Mengambil alih sistem: pompa menyiram…';
    });

    // Kirim perintah menyiram (manual mode + pompa on)
    widget.repo.startHoldWatering(_section);

    // Timer penghitung detik selama tombol ditahan
    _holdTimer?.cancel();
    _holdTimer = Timer.periodic(const Duration(seconds: 1), (t) {
      if (!_isHolding) {
        t.cancel();
        return;
      }
      setState(() {
        _holdDuration++;
      });

      // Batas aman firmware SG-1.3: maksimal 30 detik manual ON
      if (_holdDuration >= 30) {
        _stopHold(reachedLimit: true);
      }
    });
  }

  void _stopHold({bool reachedLimit = false}) {
    if (!_isHolding) return;
    final dur = math.max(1, _holdDuration);
    _isHolding = false;
    _holdTimer?.cancel();
    _holdTimer = null;

    setState(() {
      _fbType = _FbType.ok;
      _fbText = reachedLimit
          ? 'Batas aman penyiraman manual 30 detik tercapai. Pompa dimatikan.'
          : 'Penyiraman dihentikan ($dur detik). Sistem kembali ke otomatis.';
    });

    // Kirim perintah matikan pompa & kembalikan ke otomatis
    widget.repo.stopHoldWatering(dur);
  }

  void _showLogDetail(ControlLog l) {
    showDialog(
      context: context,
      builder: (ctx) => AlertDialog(
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(20)),
        title: const Text('Detail Log Eksekusi', style: TextStyle(fontWeight: FontWeight.w700)),
        content: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text('Waktu: ${DateFormat("EEEE, d MMMM y HH:mm:ss", "id_ID").format(l.time)}', style: const TextStyle(fontSize: 13, color: C.muted)),
            const SizedBox(height: 8),
            Text('Perintah: ${l.text}', style: const TextStyle(fontSize: 14, fontWeight: FontWeight.w700)),
            const SizedBox(height: 8),
            Row(
              children: [
                const Text('Status Hasil: ', style: TextStyle(fontSize: 13, color: C.muted)),
                StatusBadge(
                  l.result == LogResult.success ? 'Berhasil' : (l.result == LogResult.auto ? 'Otomatis' : 'Gagal'),
                  fg: l.result == LogResult.success ? C.ok : (l.result == LogResult.auto ? C.blue : C.bad),
                  bg: l.result == LogResult.success ? C.okBg : (l.result == LogResult.auto ? C.blueBg : C.badBg),
                ),
              ],
            ),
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
    final pump = repo.pump;
    final isPumpActive = _isHolding || pump.on;
    final secs = repo.sections;
    final safeIndex = (secs.isNotEmpty && _section < secs.length) ? _section : 0;
    final currentSection = secs.isNotEmpty ? secs[safeIndex] : null;

    final soil = currentSection?.soil ?? 0.0;
    final hum = currentSection?.hum ?? 0.0;
    final temp = currentSection?.temp ?? 0.0;

    final logs = repo.logs.take(6).toList();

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
          title: 'Kendali Jarak Jauh',
          subtitle: 'Penyiraman manual & monitoring real-time',
          leading: HeaderButton(Icons.chevron_left, onTap: widget.onBack, tooltip: 'Kembali'),
          trailing: HeaderPill(repo.online ? 'Terhubung' : 'Terputus', dot: repo.online ? C.lime : const Color(0xFFFF8F86)),
        ),
        Padding(
          padding: const EdgeInsets.fromLTRB(16, 14, 16, 0),
          child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
            // ------------------ KARTU 1: DATA KELEMBAPAN REAL-TIME ------------------
            AppCard(
              child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                Row(
                  mainAxisAlignment: MainAxisAlignment.spaceBetween,
                  children: [
                    Row(
                      children: [
                        const Icon(Icons.sensors_rounded, color: C.g1, size: 20),
                        const SizedBox(width: 8),
                        if (secs.length > 1)
                          DropdownButton<int>(
                            value: safeIndex,
                            underline: const SizedBox.shrink(),
                            style: const TextStyle(fontWeight: FontWeight.w800, fontSize: 15.5, color: C.fg),
                            items: [
                              for (var i = 0; i < secs.length; i++)
                                DropdownMenuItem(value: i, child: Text(repo.getSectionName(i))),
                            ],
                            onChanged: (v) => setState(() => _section = v ?? 0),
                          )
                        else
                          const Text(
                            'Kelembaban Real-Time',
                            style: TextStyle(fontWeight: FontWeight.w800, fontSize: 15.5),
                          ),
                      ],
                    ),
                    StatusBadge(
                      isPumpActive ? 'Pompa HIDUP' : 'Pompa MATI',
                      fg: isPumpActive ? C.ok : C.bad,
                      bg: isPumpActive ? C.okBg : C.badBg,
                    ),
                  ],
                ),
                const SizedBox(height: 14),

                // Baris Metrik Sensor Real-Time (3 Box Seragam, 1 Baris Teks Anti-Wrap)
                Row(children: [
                  _metricBox(
                    title: 'Tanah',
                    icon: Icons.spa_rounded,
                    value: repo.online && currentSection != null ? '${soil.toStringAsFixed(1)}%' : '--',
                    badge: _soilStatusText(soil),
                    fg: _soilFg(soil),
                    bg: _soilBg(soil),
                  ),
                  const SizedBox(width: 8),
                  _metricBox(
                    title: 'Udara',
                    icon: Icons.water_drop_outlined,
                    value: repo.online && currentSection != null ? '${hum.round()}%' : '--',
                    badge: _humStatusText(hum),
                    fg: C.blue,
                    bg: C.blueBg,
                  ),
                  const SizedBox(width: 8),
                  _metricBox(
                    title: 'Suhu',
                    icon: Icons.thermostat_rounded,
                    value: repo.online && currentSection != null ? '${temp.toStringAsFixed(1)}°C' : '--',
                    badge: _tempStatusText(temp),
                    fg: C.bad,
                    bg: C.badBg,
                  ),
                ]),
              ]),
            ),
            const SizedBox(height: 14),

            // ------------------ KARTU 2: TOMBOL SIRAM DINAMIS (TAHAN UNTUK MENYIRAM) ------------------
            AppCard(
              child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                Row(
                  mainAxisAlignment: MainAxisAlignment.spaceBetween,
                  children: [
                    const Text(
                      'Penyiraman Interaktif',
                      style: TextStyle(fontWeight: FontWeight.w800, fontSize: 16),
                    ),
                    Container(
                      padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 4),
                      decoration: BoxDecoration(
                        color: _isHolding ? const Color(0xFFFFF3CD) : C.soft,
                        borderRadius: BorderRadius.circular(8),
                      ),
                      child: Row(
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          Icon(
                            _isHolding ? Icons.touch_app_rounded : Icons.info_outline_rounded,
                            size: 14,
                            color: _isHolding ? C.warn : C.muted,
                          ),
                          const SizedBox(width: 4),
                          Text(
                            _isHolding ? 'Mode Manual Aktif' : 'Mode Otomatis',
                            style: TextStyle(
                              color: _isHolding ? C.warn : C.muted,
                              fontSize: 11,
                              fontWeight: FontWeight.w700,
                            ),
                          ),
                        ],
                      ),
                    ),
                  ],
                ),
                const SizedBox(height: 20),

                // TOMBOL AIR BERGELOMBANG DINAMIS (HOLD TO WATER)
                Center(
                  child: _DynamicWaterButton(
                    waveAnimation: _waveController,
                    soilMoisture: soil,
                    isHolding: _isHolding,
                    holdDuration: _holdDuration,
                    onStartHold: _startHold,
                    onStopHold: _stopHold,
                  ),
                ),
                const SizedBox(height: 18),

                // Instruksi & Penjelasan Interaktif
                Center(
                  child: AnimatedSwitcher(
                    duration: const Duration(milliseconds: 200),
                    child: _isHolding
                        ? Container(
                            key: const ValueKey('holding_hint'),
                            padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 8),
                            decoration: BoxDecoration(
                              color: C.okBg,
                              borderRadius: BorderRadius.circular(12),
                            ),
                            child: const Row(
                              mainAxisSize: MainAxisSize.min,
                              children: [
                                Icon(Icons.water_drop, color: C.ok, size: 16),
                                SizedBox(width: 6),
                                Text(
                                  'Lepas tombol untuk berhenti menyiram',
                                  style: TextStyle(color: C.ok, fontWeight: FontWeight.w700, fontSize: 12.5),
                                ),
                              ],
                            ),
                          )
                        : Container(
                            key: const ValueKey('idle_hint'),
                            padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 8),
                            decoration: BoxDecoration(
                              color: C.blueBg,
                              borderRadius: BorderRadius.circular(12),
                            ),
                            child: const Row(
                              mainAxisSize: MainAxisSize.min,
                              children: [
                                Icon(Icons.touch_app_outlined, color: C.blue, size: 16),
                                SizedBox(width: 6),
                                Text(
                                  'Tahan tombol untuk menyiram tanaman',
                                  style: TextStyle(color: C.blue, fontWeight: FontWeight.w700, fontSize: 12.5),
                                ),
                              ],
                            ),
                          ),
                  ),
                ),
                const SizedBox(height: 10),
                const Center(
                  child: Text(
                    'Tinggi air pada tombol berfluktuasi dinamis mengikuti % kelembaban tanah real-time.',
                    textAlign: TextAlign.center,
                    style: TextStyle(color: C.muted, fontSize: 11.5, fontWeight: FontWeight.w500),
                  ),
                ),
              ]),
            ),

            if (_fbType != null) ...[const SizedBox(height: 14), _feedback()],
            const SizedBox(height: 14),

            // ------------------ KARTU 3: LOG EKSEKUSI PENYIRAMAN ------------------
            AppCard(
              child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                Row(
                  mainAxisAlignment: MainAxisAlignment.spaceBetween,
                  children: [
                    const Text('Riwayat & Log Perintah', style: TextStyle(fontSize: 15, fontWeight: FontWeight.w700)),
                    if (logs.isNotEmpty)
                      GestureDetector(
                        onTap: () async {
                          await repo.clearLogs();
                          if (context.mounted) showToast(context, 'Log dibersihkan');
                        },
                        child: const Text('Bersihkan', style: TextStyle(color: C.muted, fontSize: 12)),
                      ),
                  ],
                ),
                const SizedBox(height: 8),
                if (logs.isEmpty)
                  const Padding(
                    padding: EdgeInsets.all(12),
                    child: Center(
                      child: Text('Belum ada riwayat perintah penyiraman', style: TextStyle(color: C.muted, fontSize: 12)),
                    ),
                  )
                else
                  for (var i = 0; i < logs.length; i++) _logRow(logs[i], i == 0),
              ]),
            ),
          ]),
        ),
      ],
    ),
  );
}

  Widget _metricBox({
    required String title,
    required IconData icon,
    required String value,
    required String badge,
    required Color fg,
    required Color bg,
  }) {
    return Expanded(
      child: Container(
        padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 11),
        decoration: BoxDecoration(
          color: bg,
          borderRadius: BorderRadius.circular(16),
          border: Border.all(color: fg.withOpacity(0.28), width: 1.2),
        ),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          mainAxisSize: MainAxisSize.min,
          children: [
            Row(
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: [
                Text(
                  title,
                  maxLines: 1,
                  softWrap: false,
                  style: TextStyle(color: fg, fontSize: 11.5, fontWeight: FontWeight.w700),
                ),
                Icon(icon, color: fg, size: 15),
              ],
            ),
            const SizedBox(height: 5),
            FittedBox(
              fit: BoxFit.scaleDown,
              alignment: Alignment.centerLeft,
              child: Text(
                value,
                maxLines: 1,
                softWrap: false,
                style: TextStyle(
                  color: fg,
                  fontSize: 20,
                  fontWeight: FontWeight.w900,
                  letterSpacing: -0.5,
                  fontFeatures: const [FontFeature.tabularFigures()],
                ),
              ),
            ),
            const SizedBox(height: 5),
            Container(
              padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 2),
              decoration: BoxDecoration(
                color: Colors.white,
                borderRadius: BorderRadius.circular(6),
              ),
              child: Text(
                badge,
                maxLines: 1,
                softWrap: false,
                overflow: TextOverflow.ellipsis,
                style: TextStyle(color: fg, fontSize: 10, fontWeight: FontWeight.w800),
              ),
            ),
          ],
        ),
      ),
    );
  }

  static Color _soilFg(double soil) {
    if (soil < 40) return C.bad;
    if (soil > 70) return C.blue;
    return C.ok;
  }

  static Color _soilBg(double soil) {
    if (soil < 40) return C.badBg;
    if (soil > 70) return C.blueBg;
    return C.okBg;
  }

  static String _soilStatusText(double soil) {
    if (soil < 40) return 'Kering';
    if (soil > 70) return 'Basah';
    return 'Optimal';
  }

  static String _humStatusText(double hum) {
    if (hum < 50) return 'Kering';
    if (hum > 75) return 'Lembap';
    return 'Ideal';
  }

  static String _tempStatusText(double temp) {
    if (temp > 33) return 'Panas';
    if (temp < 20) return 'Sejuk';
    return 'Normal';
  }

  Widget _feedback() {
    final (fg, bg, icon) = switch (_fbType!) {
      _FbType.ok => (C.ok, C.okBg, Icons.check_circle_outline),
      _FbType.bad => (C.bad, C.badBg, Icons.warning_amber_rounded),
      _FbType.info => (C.blue, C.blueBg, Icons.wifi),
    };
    return Container(
      padding: const EdgeInsets.all(12),
      decoration: BoxDecoration(color: bg, borderRadius: BorderRadius.circular(12)),
      child: Row(children: [
        Icon(icon, color: fg, size: 18),
        const SizedBox(width: 8),
        Expanded(child: Text(_fbText, style: TextStyle(color: fg, fontWeight: FontWeight.w600, fontSize: 13))),
      ]),
    );
  }

  Widget _logRow(ControlLog l, bool first) {
    final (label, fg, bg) = switch (l.result) {
      LogResult.failed => ('Gagal', C.bad, C.badBg),
      LogResult.auto => ('Otomatis', C.blue, C.blueBg),
      LogResult.success => ('Berhasil', C.ok, C.okBg),
    };
    return InkWell(
      onTap: () => _showLogDetail(l),
      child: Container(
        padding: const EdgeInsets.symmetric(vertical: 9),
        decoration: BoxDecoration(border: first ? null : const Border(top: BorderSide(color: C.line))),
        child: Row(children: [
          SizedBox(width: 46, child: Text(DateFormat('HH:mm').format(l.time), style: const TextStyle(color: C.muted, fontSize: 12))),
          Expanded(child: Text(l.text, style: const TextStyle(fontSize: 13))),
          const SizedBox(width: 8),
          StatusBadge(label, fg: fg, bg: bg),
        ]),
      ),
    );
  }
}

// =============================================================================
//  WIDGET TOMBOL AIR BERGELOMBANG DINAMIS (DYNAMIC WAVE WATER BUTTON)
// =============================================================================
class _DynamicWaterButton extends StatelessWidget {
  const _DynamicWaterButton({
    required this.waveAnimation,
    required this.soilMoisture,
    required this.isHolding,
    required this.holdDuration,
    required this.onStartHold,
    required this.onStopHold,
  });

  final Animation<double> waveAnimation;
  final double soilMoisture;
  final bool isHolding;
  final int holdDuration;
  final VoidCallback onStartHold;
  final VoidCallback onStopHold;

  @override
  Widget build(BuildContext context) {
    const double size = 185;
    // Persentase air di tombol mengikuti kelembaban tanah (0.08 s.d. 0.92)
    final double waterProgress = (soilMoisture / 100.0).clamp(0.08, 0.92);

    return Semantics(
      button: true,
      label: isHolding ? 'Lepas untuk berhenti menyiram' : 'Tahan untuk menyiram',
      child: GestureDetector(
        onTapDown: (_) => onStartHold(),
        onTapUp: (_) => onStopHold(),
        onTapCancel: () => onStopHold(),
        onLongPressStart: (_) => onStartHold(),
        onLongPressEnd: (_) => onStopHold(),
        onLongPressCancel: () => onStopHold(),
        child: AnimatedContainer(
          duration: const Duration(milliseconds: 200),
          width: size,
          height: size,
          decoration: BoxDecoration(
            shape: BoxShape.circle,
            color: const Color(0xFFF0F6FA),
            border: Border.all(
              color: isHolding ? const Color(0xFF1073CA) : const Color(0xFFC7E2F8),
              width: isHolding ? 5.0 : 3.5,
            ),
            boxShadow: [
              BoxShadow(
                color: (isHolding ? const Color(0xFF1A78C8) : const Color(0xFF3897E8))
                    .withOpacity(isHolding ? 0.40 : 0.18),
                blurRadius: isHolding ? 32 : 18,
                spreadRadius: isHolding ? 8 : 2,
                offset: const Offset(0, 8),
              ),
            ],
          ),
          child: ClipOval(
            child: Stack(
              alignment: Alignment.center,
              children: [
                // Gelombang Air Dinamis
                Positioned.fill(
                  child: AnimatedBuilder(
                    animation: waveAnimation,
                    builder: (context, _) {
                      return CustomPaint(
                        painter: _WavePainter(
                          progress: waterProgress,
                          waveValue: waveAnimation.value,
                          isHolding: isHolding,
                        ),
                      );
                    },
                  ),
                ),

                // Konten Di Atas Air (Teks & Indikator)
                Column(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    if (!isHolding) ...[
                      // Ikon Tetesan Air
                      Container(
                        width: 38,
                        height: 38,
                        decoration: BoxDecoration(
                          color: Colors.white.withOpacity(0.85),
                          shape: BoxShape.circle,
                          boxShadow: [
                            BoxShadow(color: Colors.black.withOpacity(0.08), blurRadius: 6),
                          ],
                        ),
                        child: const Icon(Icons.water_drop_rounded, color: Color(0xFF0F68B8), size: 22),
                      ),
                      const SizedBox(height: 6),
                      // Nilai Sensor Dinamis
                      Text(
                        '${soilMoisture.toStringAsFixed(1)}%',
                        style: const TextStyle(
                          color: Color(0xFF0B3F70),
                          fontSize: 26,
                          fontWeight: FontWeight.w900,
                          letterSpacing: -0.5,
                          shadows: [
                            Shadow(color: Colors.white, blurRadius: 4),
                          ],
                        ),
                      ),
                      const SizedBox(height: 2),
                      Container(
                        padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 2),
                        decoration: BoxDecoration(
                          color: Colors.white.withOpacity(0.9),
                          borderRadius: BorderRadius.circular(10),
                        ),
                        child: const Text(
                          'TAHAN SIRAM',
                          style: TextStyle(
                            color: Color(0xFF0F68B8),
                            fontSize: 10.5,
                            fontWeight: FontWeight.w800,
                            letterSpacing: 0.5,
                          ),
                        ),
                      ),
                    ] else ...[
                      // Tampilan Saat Tombol Sedang Ditahan (Aktif Menyiram)
                      Container(
                        width: 44,
                        height: 44,
                        decoration: BoxDecoration(
                          color: Colors.white.withOpacity(0.95),
                          shape: BoxShape.circle,
                          boxShadow: [
                            BoxShadow(color: Colors.black.withOpacity(0.12), blurRadius: 8),
                          ],
                        ),
                        child: const Icon(Icons.shower_rounded, color: Color(0xFF058527), size: 26),
                      ),
                      const SizedBox(height: 4),
                      Text(
                        '${holdDuration.toString().padLeft(2, '0')}s',
                        style: const TextStyle(
                          color: Colors.white,
                          fontSize: 28,
                          fontWeight: FontWeight.w900,
                          shadows: [
                            Shadow(color: Color(0xFF003816), blurRadius: 8, offset: Offset(0, 2)),
                          ],
                        ),
                      ),
                      Container(
                        padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 2),
                        decoration: BoxDecoration(
                          color: const Color(0xFF058527),
                          borderRadius: BorderRadius.circular(8),
                        ),
                        child: const Text(
                          'MENYIRAM…',
                          style: TextStyle(
                            color: Colors.white,
                            fontSize: 10.5,
                            fontWeight: FontWeight.w800,
                            letterSpacing: 0.8,
                          ),
                        ),
                      ),
                    ],
                  ],
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }
}

// =============================================================================
//  PAINTER DUA LAPIS GELOMBANG AIR (DUAL-LAYER SINE WAVE)
// =============================================================================
class _WavePainter extends CustomPainter {
  _WavePainter({
    required this.progress,
    required this.waveValue,
    required this.isHolding,
  });

  final double progress;
  final double waveValue;
  final bool isHolding;

  @override
  void paint(Canvas canvas, Size size) {
    // Ketinggian dasar air (0.0 progress = paling bawah, 1.0 = penuh)
    final double baseHeight = size.height * (1.0 - progress);
    final double amplitude = isHolding ? 8.0 : 4.5;
    final double speedFactor = isHolding ? 2.5 : 1.0;

    // Warna saat menyiram: Hijau segar ke Aquamarine; saat siaga: Biru Laut Tenang
    final Color backWaveColor = isHolding
        ? const Color(0x8848C774)
        : const Color(0x664DA9F5);
    final Color frontWaveColor = isHolding
        ? const Color(0xDD1E9E4B)
        : const Color(0xDD1B7ECF);

    // 1. Gambar Gelombang Belakang (Back Wave)
    final Path backPath = Path();
    backPath.moveTo(0, size.height);
    for (double x = 0; x <= size.width; x += 2) {
      final double radians = (x / size.width * 2 * math.pi) + (waveValue * speedFactor * 2 * math.pi) + math.pi;
      final double y = baseHeight + math.sin(radians) * amplitude;
      backPath.lineTo(x, y);
    }
    backPath.lineTo(size.width, size.height);
    backPath.close();

    final Paint backPaint = Paint()..color = backWaveColor;
    canvas.drawPath(backPath, backPaint);

    // 2. Gambar Gelombang Depan (Front Wave)
    final Path frontPath = Path();
    frontPath.moveTo(0, size.height);
    for (double x = 0; x <= size.width; x += 2) {
      final double radians = (x / size.width * 2 * math.pi) - (waveValue * speedFactor * 2 * math.pi);
      final double y = baseHeight + math.sin(radians) * amplitude;
      frontPath.lineTo(x, y);
    }
    frontPath.lineTo(size.width, size.height);
    frontPath.close();

    final Paint frontPaint = Paint()
      ..shader = LinearGradient(
        begin: Alignment.topCenter,
        end: Alignment.bottomCenter,
        colors: [
          frontWaveColor,
          isHolding ? const Color(0xFF0F7032) : const Color(0xFF0B5899),
        ],
      ).createShader(Rect.fromLTWH(0, baseHeight - amplitude, size.width, size.height - baseHeight + amplitude));

    canvas.drawPath(frontPath, frontPaint);
  }

  @override
  bool shouldRepaint(covariant _WavePainter oldDelegate) {
    return oldDelegate.waveValue != waveValue ||
        oldDelegate.progress != progress ||
        oldDelegate.isHolding != isHolding;
  }
}
