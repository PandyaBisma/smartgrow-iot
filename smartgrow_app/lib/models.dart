import 'package:flutter/material.dart';
import 'theme.dart';

/// Pembacaan sensor terkini satu section.
class SectionData {
  SectionData({
    this.name,
    this.espId,
    this.online = true,
    this.soil = 50,
    this.temp = 28,
    this.hum = 60,
    this.ph = 6.1,
    this.tds = 980,
  }) : prevSoil = soil;

  String? name;
  String? espId;
  bool online;
  double soil, temp, hum, ph, tds;
  double prevSoil;
}

/// Status pompa atau kipas.
class Actuator {
  Actuator({this.on = false, this.auto = true, this.section, this.endsAt});
  bool on;
  bool auto; // true = diputuskan Logika Fuzzy di ESP32, false = override manual
  int? section; // pompa: section yang disiram (null = semua)
  DateTime? endsAt; // pompa: waktu penyiraman berakhir
}

enum LogResult { success, failed, auto }

class ControlLog {
  ControlLog(this.time, this.text, this.result);
  final DateTime time;
  final String text;
  final LogResult result;
}

class CommandResult {
  const CommandResult(this.ok, this.message);
  final bool ok;
  final String message;
}

enum HistoryRange {
  daily('Harian', 24),
  weekly('Mingguan', 7),
  monthly('Bulanan', 30);

  const HistoryRange(this.label, this.count);
  final String label;
  final int count;

  String get span => switch (this) {
        HistoryRange.daily => '24 jam terakhir',
        HistoryRange.weekly => '7 hari terakhir',
        HistoryRange.monthly => '30 hari terakhir',
      };
}

class HistoryPoint {
  const HistoryPoint({
    required this.label,
    required this.full,
    required this.temp,
    required this.hum,
    required this.soil,
    required this.ph,
    required this.tds,
  });
  final String label; // label sumbu X
  final String full; // label lengkap untuk daftar dan tooltip
  final double temp, hum, soil, ph, tds;
}

enum Metric {
  temp('Suhu', '°C', 1),
  hum('Udara', '%', 0),
  soil('Tanah', '%', 0),
  ph('pH', '', 2),
  tds('TDS', ' ppm', 0);

  const Metric(this.label, this.unit, this.decimals);
  final String label;
  final String unit;
  final int decimals;

  double of(HistoryPoint p) => switch (this) {
        Metric.temp => p.temp,
        Metric.hum => p.hum,
        Metric.soil => p.soil,
        Metric.ph => p.ph,
        Metric.tds => p.tds,
      };
}

class SoilStatus {
  const SoilStatus(this.label, this.fg, this.bg, this.bar);
  final String label;
  final Color fg, bg, bar;
}

SoilStatus soilStatus(double v) {
  if (v < 35) return const SoilStatus('Kering', C.warn, C.warnBg, C.warn);
  if (v > 72) return const SoilStatus('Basah', C.blue, C.blueBg, C.blue);
  return const SoilStatus('Normal', C.ok, C.okBg, C.g2);
}

/// Angka dengan koma desimal (format Indonesia).
String fmt(double v, [int decimals = 1]) => v.toStringAsFixed(decimals).replaceAll('.', ',');
