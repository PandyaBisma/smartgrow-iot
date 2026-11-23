import 'package:firebase_core/firebase_core.dart' show FirebaseOptions;

class DefaultFirebaseOptions {
  static FirebaseOptions get currentPlatform => const FirebaseOptions(
        apiKey: 'YOUR_FIREBASE_API_KEY',
        appId: '1:YOUR_PROJECT_NUMBER:android:YOUR_APP_ID',
        messagingSenderId: 'YOUR_MESSAGING_SENDER_ID',
        projectId: 'smartgrow-71b83',
        databaseURL: 'https://smartgrow-71b83-default-rtdb.asia-southeast1.firebasedatabase.app',
        storageBucket: 'smartgrow-71b83.firebasestorage.app',
      );
}
