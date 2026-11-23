import 'package:firebase_auth/firebase_auth.dart';
import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../config.dart';

abstract class AuthService extends ChangeNotifier {
  /// Nama pengguna yang sedang masuk, atau null.
  String? get user;
  Future<void> init();

  /// Mengembalikan pesan error, atau null jika berhasil.
  Future<String?> signIn(String username, String password);
  Future<void> signOut();
}

const _loginError = 'Username atau sandi tidak sesuai';

String _pretty(String name) => name.isEmpty ? name : name[0].toUpperCase() + name.substring(1);

/// Login lokal untuk mode simulasi: user / smartgrow.
class SimulatedAuthService extends AuthService {
  String? _user;
  @override
  String? get user => _user;

  @override
  Future<void> init() async {
    final p = await SharedPreferences.getInstance();
    _user = p.getString('user');
  }

  @override
  Future<String?> signIn(String username, String password) async {
    await Future.delayed(const Duration(milliseconds: 700));
    if (username.toLowerCase() == 'user' && password == 'smartgrow') {
      _user = 'User';
      (await SharedPreferences.getInstance()).setString('user', _user!);
      notifyListeners();
      return null;
    }
    return _loginError;
  }

  @override
  Future<void> signOut() async {
    _user = null;
    (await SharedPreferences.getInstance()).remove('user');
    notifyListeners();
  }
}

/// Firebase Authentication (email + sandi). Username tanpa '@' dipetakan ke
/// `<username>@${AppConfig.authEmailDomain}`.
class FirebaseAuthService extends AuthService {
  final _auth = FirebaseAuth.instance;
  String? _user;

  @override
  String? get user => _user;

  String _nameOf(User u) => _pretty((u.email ?? 'user').split('@').first);

  @override
  Future<void> init() async {
    final u = _auth.currentUser;
    _user = u == null ? null : _nameOf(u);
  }

  @override
  Future<String?> signIn(String username, String password) async {
    final email = username.contains('@') ? username : '$username@${AppConfig.authEmailDomain}';
    try {
      final cred = await _auth.signInWithEmailAndPassword(email: email, password: password);
      _user = _nameOf(cred.user!);
      notifyListeners();
      return null;
    } on FirebaseAuthException catch (e) {
      if (e.code == 'network-request-failed') return 'Tidak ada koneksi internet';
      return _loginError;
    } catch (_) {
      return 'Gagal masuk. Coba lagi.';
    }
  }

  @override
  Future<void> signOut() async {
    await _auth.signOut();
    _user = null;
    notifyListeners();
  }
}
