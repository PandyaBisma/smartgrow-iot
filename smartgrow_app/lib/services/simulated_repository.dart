import 'dart:async';
import 'dart:math';

import 'package:intl/intl.dart';

import '../models.dart';
import 'device_repository.dart';

/// Simulasi sensor dan aktuator, untuk menjalankan aplikasi tanpa perangkat atau Firebase.
class SimulatedDeviceRepository extends DeviceRepository {
  final _rng = Random();
  Timer? _timer;
  int _n = 0;

  bool _online = true;
  bool fastDemo = true; // penyiraman 10x lebih cepat dari durasi yang dipilih

  final _offsets = [0.4, -0.2, 0.6, -0.1];
  final List<SectionData> _sections = [
    SectionData(name: 'Vertical Garden', soil: 55, temp: 28.2),
  ];
  Actuator _pump = Actuator();
  Actuator _fan = Actuator();
  double _pumpRate = 0.7;
  DateTime _last = DateTime.now();
  final List<ControlLog> _logs = [];
  final Map<String, List<HistoryPoint>> _cache = {};

  SimulatedDeviceRepository() {
    final now = DateTime.now();
    _logs.add(ControlLog(now.subtract(const Duration(minutes: 90)), 'Penyiraman 5 menit · Selesai', LogResult.success));
    _logs.add(ControlLog(now.subtract(const Duration(hours: 3)), 'Kipas dinyalakan · otomatis (Fuzzy)', LogResult.auto));
  }

  @override
  bool get isSimulation => true;
  @override
  bool get online => _online;
  @override
  List<SectionData> get sections => _sections;
  @override
  Actuator get pump => _pump;
  @override
  Actuator get fan => _fan;
  @override
  List<ControlLog> get logs => List.unmodifiable(_logs);
  @override
  DateTime get lastUpdate => _last;

  void setOnline(bool v) {
    _online = v;
    notifyListeners();
  }

  void setFastDemo(bool v) {
    fastDemo = v;
    notifyListeners();
  }

  @override
  void start() {
    _timer ??= Timer.periodic(const Duration(seconds: 1), (_) => _onSecond());
  }

  @override
  void stop() {
    _timer?.cancel();
    _timer = null;
  }

  @override
  Future<void> refresh() async {
    await Future.delayed(const Duration(milliseconds: 500));
    _dataTick();
    notifyListeners();
  }

  @override
  void dispose() {
    stop();
    super.dispose();
  }

  // ---- siklus waktu -------------------------------------------------------

  void _onSecond() {
    _n++;
    final end = _pump.endsAt;
    if (_pump.on && end != null && DateTime.now().isAfter(end)) {
      _pump = Actuator();
      _addLog('Penyiraman selesai', LogResult.auto, notify: false);
    }
    if (_n.isEven) _dataTick();
    notifyListeners();
  }

  double _rnd(double a, double b) => a + _rng.nextDouble() * (b - a);

  double _tempTarget() {
    final d = DateTime.now();
    final h = d.hour + d.minute / 60;
    return 26.3 + 3.2 * sin(2 * pi * (h - 9) / 24);
  }

  void _dataTick() {
    if (!_online) return;
    for (var i = 0; i < _sections.length; i++) {
      final s = _sections[i];
      s.prevSoil = s.soil;
      s.temp = (s.temp + (_tempTarget() + _offsets[i] - s.temp) * 0.05 + _rnd(-0.08, 0.08) - (_fan.on ? 0.25 : 0)).clamp(20.0, 38.0).toDouble();
      s.hum = (s.hum + (62 - s.hum) * 0.03 + _rnd(-0.4, 0.4) + (_fan.on ? -0.2 : 0)).clamp(30.0, 95.0).toDouble();
      s.soil = (s.soil - (0.06 + _rnd(0, 0.05))).clamp(5.0, 95.0).toDouble();
      if (_pump.on && (_pump.section == null || _pump.section == i)) {
        s.soil = (s.soil + _pumpRate).clamp(5.0, 95.0).toDouble();
      }
      s.ph = (s.ph + _rnd(-0.02, 0.02) + (6.1 - s.ph) * 0.05).clamp(5.0, 7.5).toDouble();
      s.tds = (s.tds + _rnd(-4, 4) + (980 - s.tds) * 0.03).clamp(600.0, 1400.0).toDouble();
    }
    _last = DateTime.now();

    // Pengganti sederhana untuk Logika Fuzzy di ESP32.
    final t = _sections.map((s) => s.temp).reduce((a, b) => a + b) / _sections.length;
    if (_fan.auto) {
      if (!_fan.on && t > 28.5) {
        _fan.on = true;
        _addLog('Kipas dinyalakan · otomatis (Fuzzy)', LogResult.auto, notify: false);
      } else if (_fan.on && t < 27.5) {
        _fan.on = false;
        _addLog('Kipas dimatikan · otomatis (Fuzzy)', LogResult.auto, notify: false);
      }
    }
    if (_pump.auto && !_pump.on) {
      final i = _sections.indexWhere((s) => s.soil < 30);
      if (i > -1) {
        _startPump(i, 3, auto: true);
        _addLog('Penyiraman 3 menit · ${getSectionName(i)} · otomatis (Fuzzy)', LogResult.auto, notify: false);
      }
    }
  }

  void _startPump(int section, int minutes, {required bool auto}) {
    final ms = minutes * 60000 ~/ (fastDemo ? 10 : 1);
    final ticks = max(1, ms / 2000);
    _pumpRate = minutes * 3 / ticks; // +3% kelembapan tanah per menit
    _pump = Actuator(on: true, auto: auto, section: section, endsAt: DateTime.now().add(Duration(milliseconds: ms)));
  }

  void _addLog(String text, LogResult r, {bool notify = true}) {
    _logs.insert(0, ControlLog(DateTime.now(), text, r));
    if (_logs.length > 30) _logs.removeLast();
    if (notify) notifyListeners();
  }

  // ---- perintah ------------------------------------------------------------

  static const _offlineMsg = 'Gagal: perangkat tidak terhubung. Perintah tidak dikirim.';

  Future<CommandResult> _send(String label, void Function() apply, {String? okText}) async {
    if (!_online) {
      _addLog(label, LogResult.failed);
      return const CommandResult(false, _offlineMsg);
    }
    await Future.delayed(const Duration(milliseconds: 700)); // simulasi MQTT + Firebase
    if (!_online) {
      _addLog(label, LogResult.failed);
      return const CommandResult(false, 'Gagal: koneksi terputus saat mengirim.');
    }
    apply();
    _addLog(okText ?? label, LogResult.success);
    return const CommandResult(true, 'Perintah terkirim ke perangkat');
  }

  @override
  Future<CommandResult> startHoldWatering(int section) => _send(
        'Penyiraman manual dimulai (tahan tombol)',
        () {
          _pumpRate = 0.5;
          _pump = Actuator(on: true, auto: false);
        },
      );

  @override
  Future<CommandResult> stopHoldWatering(int seconds) => _send(
        'Penyiraman manual selesai ($seconds detik)',
        () => _pump = Actuator(),
      );

  @override
  Future<CommandResult> water(int section, int minutes) => _send(
        'Penyiraman $minutes menit · ${getSectionName(section)}',
        () => _startPump(section, minutes, auto: false),
      );

  @override
  Future<CommandResult> stopWater() => _send('Penyiraman dihentikan', () => _pump = Actuator());

  @override
  Future<CommandResult> setPump(bool on) {
    return _send('Pompa nutrisi ${on ? 'dinyalakan' : 'dimatikan'} · manual', () {
      _pumpRate = 0.5;
      _pump = Actuator(on: on, auto: false);
    });
  }

  @override
  Future<CommandResult> setFan(bool on) =>
      _send('Kipas ${on ? 'dinyalakan' : 'dimatikan'} · manual', () => _fan = Actuator(on: on, auto: false));

  @override
  Future<CommandResult> restoreAuto() => _send('Kendali dikembalikan ke otomatis (Fuzzy)', () {
        if (_pump.endsAt == null) _pump = Actuator(); // jangan potong penyiraman berdurasi
        _pump.auto = true;
        _fan.auto = true;
      });

  @override
  Future<CommandResult> testRelays() =>
      _send('Uji relai P1..P6 dijalankan (2s/relai)', () {});

  @override
  Future<CommandResult> resetAlarm(String alarmType) =>
      _send('Reset alarm $alarmType berhasil dikirim', () {});

  @override
  Future<void> clearLogs() async {
    _logs.clear();
    notifyListeners();
  }

  // ---- riwayat (data contoh deterministik) ---------------------------------

  @override
  Future<List<HistoryPoint>> history(int section, HistoryRange range) async {
    final now = DateTime.now();
    final key = '$section-${range.name}-${now.hour}';
    return _cache[key] ??= _generate(section, range, now);
  }

  List<HistoryPoint> _generate(int section, HistoryRange range, DateTime now) {
    final r = Random(900 + section * 53 + range.index + 1);
    final n = range.count;
    final out = <HistoryPoint>[];
    for (var i = 0; i < n; i++) {
      final back = n - 1 - i;
      late DateTime d;
      late String label, full;
      late int h;
      if (range == HistoryRange.daily) {
        d = now.subtract(Duration(hours: back));
        h = d.hour;
        label = '${h.toString().padLeft(2, '0')}:00';
        full = '$label · ${DateFormat('d MMM', 'id_ID').format(d)}';
      } else {
        d = now.subtract(Duration(days: back));
        h = 14;
        label = range == HistoryRange.weekly ? DateFormat('E', 'id_ID').format(d) : '${d.day}/${d.month}';
        full = DateFormat('E, d MMM', 'id_ID').format(d);
      }
      final cyc = sin(2 * pi * (h - 9) / 24);
      final saw = ((i * 7 + section * 3) % 11) / 11;
      final daily = range == HistoryRange.daily;
      out.add(HistoryPoint(
        label: label,
        full: full,
        temp: 26.3 + section * 0.2 + (daily ? 3.2 * cyc : 1.2 * cyc + (r.nextDouble() - .5) * 1.6) + (r.nextDouble() - .5) * .8,
        hum: 62 - (daily ? 8 * cyc : 3 * cyc) + (r.nextDouble() - .5) * 5,
        soil: (72 - saw * 38 - section * 3 + (r.nextDouble() - .5) * 6).clamp(22.0, 82.0).toDouble(),
        ph: 6.05 + (r.nextDouble() - .5) * .5,
        tds: 980 + (r.nextDouble() - .5) * 160,
      ));
    }
    return out;
  }
}
