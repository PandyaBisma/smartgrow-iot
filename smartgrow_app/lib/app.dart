import 'package:flutter/material.dart';

import 'screens/control_screen.dart';
import 'screens/history_screen.dart';
import 'screens/home_screen.dart';
import 'screens/login_screen.dart';
import 'screens/realtime_screen.dart';
import 'screens/settings_screen.dart';
import 'services/auth_service.dart';
import 'services/device_repository.dart';
import 'theme.dart';

class SmartGrowApp extends StatelessWidget {
  const SmartGrowApp({super.key, required this.auth, required this.repo});
  final AuthService auth;
  final DeviceRepository repo;

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'SmartGrow',
      debugShowCheckedModeBanner: false,
      theme: buildTheme(),
      home: ListenableBuilder(
        listenable: auth,
        builder: (context, _) => auth.user == null ? LoginScreen(auth: auth) : HomeShell(auth: auth, repo: repo),
      ),
    );
  }
}

/// Kerangka setelah login: lima tab dengan bilah navigasi gelap melayang.
class HomeShell extends StatefulWidget {
  const HomeShell({super.key, required this.auth, required this.repo});
  final AuthService auth;
  final DeviceRepository repo;

  @override
  State<HomeShell> createState() => _HomeShellState();
}

class _HomeShellState extends State<HomeShell> {
  int _tab = 0; // 0 beranda, 1 real-time, 2 kendali, 3 riwayat, 4 setelan
  int _section = 0;

  @override
  void initState() {
    super.initState();
    widget.repo.start();
  }

  @override
  void dispose() {
    widget.repo.stop();
    super.dispose();
  }

  void _go(int t) => setState(() => _tab = t);

  Widget _page() {
    final repo = widget.repo;
    final name = widget.auth.user ?? '';
    switch (_tab) {
      case 1:
        return RealtimeScreen(repo: repo, section: _section, onSection: (i) => setState(() => _section = i), onBack: () => _go(0));
      case 2:
        return ControlScreen(repo: repo, onBack: () => _go(0));
      case 3:
        return HistoryScreen(repo: repo, onBack: () => _go(0));
      case 4:
        return SettingsScreen(repo: repo, userName: name, onLogout: widget.auth.signOut);
      default:
        return HomeScreen(
          repo: repo,
          userName: name,
          onLogout: widget.auth.signOut,
          onOpenSection: (i) => setState(() {
            _section = i;
            _tab = 1;
          }),
          onNavigate: _go,
        );
    }
  }

  @override
  Widget build(BuildContext context) {
    final bottom = MediaQuery.of(context).padding.bottom;
    return Scaffold(
      body: Stack(children: [
        // Layar sensor diperbarui lewat listener repository (tanpa polling).
        Positioned.fill(
          child: ListenableBuilder(listenable: widget.repo, builder: (context, _) => _page()),
        ),
        Positioned(left: 16, right: 16, bottom: 12 + bottom, child: _NavPill(index: _tab, onTap: _go)),
      ]),
    );
  }
}

class _NavPill extends StatelessWidget {
  const _NavPill({required this.index, required this.onTap});
  final int index;
  final ValueChanged<int> onTap;

  static const _items = [
    (Icons.home_rounded, 'Beranda'),
    (Icons.sensors_rounded, 'Real-Time'),
    (Icons.water_drop_rounded, 'Penyiraman'),
    (Icons.history_rounded, 'Riwayat'),
    (Icons.settings_rounded, 'Setelan'),
  ];

  @override
  Widget build(BuildContext context) {
    return Container(
      padding: const EdgeInsets.all(6),
      decoration: BoxDecoration(
        color: C.nav,
        borderRadius: BorderRadius.circular(26),
        boxShadow: const [BoxShadow(color: Color(0x5910281A), blurRadius: 28, offset: Offset(0, 10))],
      ),
      child: Row(children: [
        for (final (i, it) in _items.indexed)
          Expanded(
            child: Semantics(
              button: true,
              selected: i == index,
              label: it.$2,
              child: GestureDetector(
                behavior: HitTestBehavior.opaque,
                onTap: () => onTap(i),
                child: AnimatedContainer(
                  duration: const Duration(milliseconds: 180),
                  padding: const EdgeInsets.symmetric(vertical: 7),
                  decoration: BoxDecoration(color: i == index ? C.lime : Colors.transparent, borderRadius: BorderRadius.circular(20)),
                  child: Column(mainAxisSize: MainAxisSize.min, children: [
                    Icon(it.$1, size: 20, color: i == index ? C.nav : C.navFg),
                    const SizedBox(height: 2),
                    FittedBox(
                      fit: BoxFit.scaleDown,
                      child: Text(it.$2, style: TextStyle(fontSize: 10, fontWeight: FontWeight.w600, color: i == index ? C.nav : C.navFg)),
                    ),
                  ]),
                ),
              ),
            ),
          ),
      ]),
    );
  }
}
