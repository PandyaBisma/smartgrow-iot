/// Konfigurasi aplikasi.
///
/// `useFirebase = false` -> data sensor disimulasikan di aplikasi (login: user / smartgrow).
/// `useFirebase = true`  -> membaca/menulis Firebase Realtime Database dan memakai Firebase Authentication.
/// Sebelum mengaktifkannya, jalankan `flutterfire configure` (lihat README.md).
class AppConfig {
  static const bool useFirebase = true;

  /// ID perangkat = node utama di Firebase: devices/<deviceId>
  static const String deviceId = 'vgarden-01';

  static const List<String> sectionNames = ['Vertical Garden'];

  /// Username tanpa '@' dipetakan ke email ini untuk Firebase Authentication.
  static const String authEmailDomain = 'smartgrow.app';

  /// Perangkat dianggap terputus jika status/lastSeen lebih lama dari ini.
  static const Duration offlineAfter = Duration(seconds: 45);
}
