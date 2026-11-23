import 'package:flutter/foundation.dart';

import '../models.dart';

/// Sumber data dan jalur perintah untuk satu perangkat vertical garden.
/// UI hanya bergantung pada kelas ini, sehingga mode simulasi dan Firebase bisa ditukar.
abstract class DeviceRepository extends ChangeNotifier {
  bool get online;
  List<SectionData> get sections;
  Actuator get pump;
  Actuator get fan;
  List<ControlLog> get logs;
  DateTime get lastUpdate;

  /// true jika data hanya simulasi (Setelan menampilkan tombol uji).
  bool get isSimulation => false;

  /// Nama unit vertical garden dinamis.
  String getSectionName(int index) {
    if (index >= 0 && index < sections.length) {
      final s = sections[index];
      if (s.name != null && s.name!.trim().isNotEmpty) return s.name!;
    }
    return 'Vertical Garden';
  }

  void start();
  void stop();
  Future<void> refresh() async {}

  Future<List<HistoryPoint>> history(int section, HistoryRange range);

  Future<CommandResult> water(int section, int minutes);
  Future<CommandResult> stopWater();
  Future<CommandResult> startHoldWatering(int section) => setPump(true);
  Future<CommandResult> stopHoldWatering(int seconds) => stopWater();
  Future<CommandResult> setPump(bool on);
  Future<CommandResult> setFan(bool on);
  Future<CommandResult> restoreAuto();
  Future<CommandResult> testRelays();
  Future<CommandResult> resetAlarm(String alarmType);
  Future<void> clearLogs();
}
