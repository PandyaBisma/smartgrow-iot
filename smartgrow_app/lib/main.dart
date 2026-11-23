import 'package:firebase_core/firebase_core.dart';
import 'package:flutter/material.dart';
import 'package:intl/date_symbol_data_local.dart';

import 'app.dart';
import 'config.dart';
import 'firebase_options.dart';
import 'services/auth_service.dart';
import 'services/device_repository.dart';
import 'services/firebase_repository.dart';
import 'services/simulated_repository.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await initializeDateFormatting('id_ID');

  late final AuthService auth;
  late final DeviceRepository repo;
  if (AppConfig.useFirebase) {
    await Firebase.initializeApp(options: DefaultFirebaseOptions.currentPlatform);
    auth = FirebaseAuthService();
    repo = FirebaseDeviceRepository(AppConfig.deviceId);
  } else {
    auth = SimulatedAuthService();
    repo = SimulatedDeviceRepository();
  }
  await auth.init();

  runApp(SmartGrowApp(auth: auth, repo: repo));
}
