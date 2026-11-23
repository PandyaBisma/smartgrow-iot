import 'package:flutter/material.dart';

import '../services/auth_service.dart';
import '../theme.dart';

class LoginScreen extends StatefulWidget {
  const LoginScreen({super.key, required this.auth});
  final AuthService auth;

  @override
  State<LoginScreen> createState() => _LoginScreenState();
}

class _LoginScreenState extends State<LoginScreen> {
  final _user = TextEditingController();
  final _pass = TextEditingController();
  bool _show = false, _busy = false, _forgot = false;
  String _error = '';

  @override
  void dispose() {
    _user.dispose();
    _pass.dispose();
    super.dispose();
  }

  Future<void> _submit() async {
    FocusScope.of(context).unfocus();
    if (_user.text.trim().isEmpty || _pass.text.isEmpty) {
      setState(() => _error = 'Isi username dan sandi terlebih dahulu');
      return;
    }
    setState(() {
      _busy = true;
      _error = '';
    });
    final err = await widget.auth.signIn(_user.text.trim(), _pass.text);
    if (!mounted) return;
    setState(() {
      _busy = false;
      _error = err ?? '';
    });
  }

  @override
  Widget build(BuildContext context) {
    final top = MediaQuery.of(context).padding.top;
    return Scaffold(
      backgroundColor: C.card,
      resizeToAvoidBottomInset: true,
      body: SingleChildScrollView(
        child: ConstrainedBox(
          constraints: BoxConstraints(minHeight: MediaQuery.of(context).size.height),
          child: Column(children: [
            Container(
              width: double.infinity,
              padding: EdgeInsets.fromLTRB(16, top + 40, 16, 64),
              decoration: const BoxDecoration(gradient: LinearGradient(begin: Alignment.topLeft, end: Alignment.bottomRight, colors: [C.g1, C.g2])),
              child: Column(children: [
                Container(
                  width: 76,
                  height: 76,
                  decoration: const BoxDecoration(color: Colors.white, shape: BoxShape.circle, boxShadow: [BoxShadow(color: Color(0x2E000000), blurRadius: 24, offset: Offset(0, 8))]),
                  child: const Icon(Icons.spa_rounded, color: C.g1, size: 38),
                ),
                const SizedBox(height: 12),
                const Text('SmartGrow', style: TextStyle(color: Colors.white, fontSize: 26, fontWeight: FontWeight.w800, letterSpacing: -0.5)),
                const SizedBox(height: 4),
                const Text('Pantau & kendalikan lahan dari mana saja', style: TextStyle(color: Colors.white70, fontSize: 13)),
              ]),
            ),
            Transform.translate(
              offset: const Offset(0, -30),
              child: Container(
                width: double.infinity,
                padding: const EdgeInsets.fromLTRB(16, 24, 16, 24),
                decoration: const BoxDecoration(color: C.card, borderRadius: BorderRadius.vertical(top: Radius.circular(26))),
                child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                  const Text('Selamat datang', style: TextStyle(fontSize: 20, fontWeight: FontWeight.w800)),
                  const Text('Masuk untuk melanjutkan', style: TextStyle(color: C.muted, fontSize: 13)),
                  const SizedBox(height: 16),
                  _field(_user, 'Username', Icons.person_outline, action: TextInputAction.next),
                  const SizedBox(height: 12),
                  _field(_pass, 'Sandi', Icons.lock_outline,
                      obscure: !_show,
                      action: TextInputAction.done,
                      suffix: IconButton(
                        tooltip: 'Tampilkan sandi',
                        icon: Icon(_show ? Icons.visibility_off_outlined : Icons.visibility_outlined, color: C.muted),
                        onPressed: () => setState(() => _show = !_show),
                      )),
                  if (_error.isNotEmpty) ...[
                    const SizedBox(height: 12),
                    _banner(Icons.warning_amber_rounded, _error, C.bad, C.badBg),
                  ],
                  if (_forgot) ...[
                    const SizedBox(height: 12),
                    _banner(Icons.info_outline, 'Reset sandi dilakukan oleh admin sistem. Hubungi pengelola perangkat Anda.', C.blue, C.blueBg),
                  ],
                  const SizedBox(height: 14),
                  SizedBox(
                    height: 50,
                    child: DecoratedBox(
                      decoration: BoxDecoration(
                        gradient: const LinearGradient(colors: [C.g1, C.g2]),
                        borderRadius: BorderRadius.circular(14),
                        boxShadow: const [BoxShadow(color: Color(0x4D1D7032), blurRadius: 16, offset: Offset(0, 6))],
                      ),
                      child: Material(
                        type: MaterialType.transparency,
                        child: InkWell(
                          borderRadius: BorderRadius.circular(14),
                          onTap: _busy ? null : _submit,
                          child: Center(
                            child: _busy
                                ? const SizedBox(width: 22, height: 22, child: CircularProgressIndicator(strokeWidth: 2.5, color: Colors.white))
                                : const Row(mainAxisSize: MainAxisSize.min, children: [
                                    Text('Masuk', style: TextStyle(color: Colors.white, fontWeight: FontWeight.w700, fontSize: 15)),
                                    SizedBox(width: 8),
                                    Icon(Icons.arrow_forward_rounded, color: Colors.white, size: 18),
                                  ]),
                          ),
                        ),
                      ),
                    ),
                  ),
                  TextButton(
                    onPressed: () => setState(() => _forgot = !_forgot),
                    child: const Text('Lupa sandi?', style: TextStyle(color: C.g1, fontWeight: FontWeight.w600)),
                  ),
                  const SizedBox(height: 8),
                  const Text('SmartGrow v1.0', textAlign: TextAlign.center, style: TextStyle(color: C.muted, fontSize: 11.5)),
                ]),
              ),
            ),
          ]),
        ),
      ),
    );
  }

  Widget _field(TextEditingController c, String hint, IconData icon, {bool obscure = false, Widget? suffix, TextInputAction? action}) {
    return TextField(
      controller: c,
      obscureText: obscure,
      textInputAction: action,
      autocorrect: false,
      enableSuggestions: false,
      onSubmitted: (_) {
        if (action == TextInputAction.done) _submit();
      },
      decoration: InputDecoration(
        hintText: hint,
        hintStyle: const TextStyle(color: C.muted),
        prefixIcon: Icon(icon, color: C.muted),
        suffixIcon: suffix,
        filled: true,
        fillColor: C.soft,
        contentPadding: const EdgeInsets.symmetric(vertical: 15),
        border: OutlineInputBorder(borderRadius: BorderRadius.circular(14), borderSide: BorderSide.none),
        focusedBorder: OutlineInputBorder(borderRadius: BorderRadius.circular(14), borderSide: const BorderSide(color: C.g2, width: 1.5)),
      ),
    );
  }

  Widget _banner(IconData icon, String text, Color fg, Color bg) => Container(
        padding: const EdgeInsets.all(12),
        decoration: BoxDecoration(color: bg, borderRadius: BorderRadius.circular(12)),
        child: Row(crossAxisAlignment: CrossAxisAlignment.start, children: [
          Icon(icon, color: fg, size: 18),
          const SizedBox(width: 8),
          Expanded(child: Text(text, style: TextStyle(color: fg, fontWeight: FontWeight.w600, fontSize: 13))),
        ]),
      );
}
