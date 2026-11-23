import 'package:flutter_test/flutter_test.dart';
import 'package:smartgrow/app.dart';
import 'package:smartgrow/services/auth_service.dart';
import 'package:smartgrow/services/simulated_repository.dart';

void main() {
  testWidgets('SmartGrow app smoke test', (WidgetTester tester) async {
    final auth = SimulatedAuthService();
    final repo = SimulatedDeviceRepository();
    await tester.pumpWidget(SmartGrowApp(auth: auth, repo: repo));
    expect(find.text('SmartGrow'), findsWidgets);
    expect(find.text('Selamat datang'), findsOneWidget);
  });
}
