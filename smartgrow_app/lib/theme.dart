import 'package:flutter/material.dart';

/// Palet warna mengikuti desain Figma SmartGrow.
class C {
  static const g1 = Color(0xFF1D7032);
  static const g2 = Color(0xFF46A64F);
  static const bg = Color(0xFFF3F7F4);
  static const card = Colors.white;
  static const fg = Color(0xFF10281A);
  static const muted = Color(0xFF68786F);
  static const line = Color(0xFFDFE7E1);
  static const soft = Color(0xFFF1F6F2);
  static const lime = Color(0xFFBDEA4A);
  static const nav = Color(0xFF10281A);
  static const navFg = Color(0xFF9FB3A5);
  static const ok = Color(0xFF2E7D32);
  static const okBg = Color(0xFFE3F3E5);
  static const warn = Color(0xFFA85F00);
  static const warnBg = Color(0xFFFFF0D3);
  static const bad = Color(0xFFC62828);
  static const badBg = Color(0xFFFDE8E7);
  static const blue = Color(0xFF1A78C8);
  static const blueBg = Color(0xFFE1F1FB);
  static const barSoft = Color(0xFFCFE6D3);
  static const onHeader = Color(0x2EFFFFFF); // putih 18%
}

const cardShadow = [
  BoxShadow(color: Color(0x0F10281A), blurRadius: 18, offset: Offset(0, 6)),
];

ThemeData buildTheme() {
  return ThemeData(
    useMaterial3: true,
    colorScheme: ColorScheme.fromSeed(seedColor: C.g1),
    scaffoldBackgroundColor: C.bg,
    textTheme: Typography.blackMountainView.apply(bodyColor: C.fg, displayColor: C.fg),
    splashFactory: InkRipple.splashFactory,
  );
}
