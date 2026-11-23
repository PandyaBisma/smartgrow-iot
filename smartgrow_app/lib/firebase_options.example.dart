import 'package:firebase_core/firebase_core.dart' show FirebaseOptions;

/// Template konfigurasi Firebase.
/// Jalankan `flutterfire configure` untuk menghasilkan file ini secara otomatis dari proyek Firebase Anda.
class DefaultFirebaseOptions {
  static FirebaseOptions get currentPlatform => const FirebaseOptions(
        apiKey: 'YOUR_FIREBASE_API_KEY',
        appId: '1:YOUR_PROJECT_NUMBER:android:YOUR_APP_ID',
        messagingSenderId: 'YOUR_MESSAGING_SENDER_ID',
        projectId: 'your-firebase-project-id',
        databaseURL: 'https://your-firebase-project-id-default-rtdb.asia-southeast1.firebasedatabase.app',
        storageBucket: 'your-firebase-project-id.firebasestorage.app',
      );
}
