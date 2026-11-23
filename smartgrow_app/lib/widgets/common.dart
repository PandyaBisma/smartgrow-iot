import 'package:flutter/material.dart';

import '../theme.dart';

/// Kartu putih dengan bayangan lembut.
class AppCard extends StatelessWidget {
  const AppCard({super.key, required this.child, this.padding = const EdgeInsets.all(14), this.onTap});
  final Widget child;
  final EdgeInsets padding;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    return Container(
      decoration: BoxDecoration(color: C.card, borderRadius: BorderRadius.circular(20), boxShadow: cardShadow),
      child: Material(
        type: MaterialType.transparency,
        child: InkWell(
          borderRadius: BorderRadius.circular(20),
          onTap: onTap,
          child: Padding(padding: padding, child: child),
        ),
      ),
    );
  }
}

class StatusBadge extends StatelessWidget {
  const StatusBadge(this.text, {super.key, required this.fg, required this.bg, this.large = false});
  final String text;
  final Color fg, bg;
  final bool large;

  @override
  Widget build(BuildContext context) {
    return Container(
      padding: EdgeInsets.symmetric(horizontal: large ? 12 : 8, vertical: large ? 7 : 2),
      decoration: BoxDecoration(color: bg, borderRadius: BorderRadius.circular(99)),
      child: Text(text, style: TextStyle(color: fg, fontSize: large ? 12 : 10.5, fontWeight: FontWeight.w700)),
    );
  }
}

/// Kotak ikon kecil berwarna.
class IconBox extends StatelessWidget {
  const IconBox(this.icon, {super.key, required this.fg, required this.bg, this.size = 30});
  final IconData icon;
  final Color fg, bg;
  final double size;

  @override
  Widget build(BuildContext context) => Container(
        width: size,
        height: size,
        decoration: BoxDecoration(color: bg, borderRadius: BorderRadius.circular(10)),
        child: Icon(icon, color: fg, size: size * 0.55),
      );
}

/// Header hijau melengkung yang dipakai semua layar.
class GreenHeader extends StatelessWidget {
  const GreenHeader({
    super.key,
    required this.title,
    this.eyebrow,
    this.subtitle,
    this.leading,
    this.trailing,
    this.bottom,
    this.bottomPad = 24,
  });
  final String title;
  final String? eyebrow, subtitle;
  final Widget? leading, trailing, bottom;
  final double bottomPad;

  @override
  Widget build(BuildContext context) {
    final top = MediaQuery.of(context).padding.top;
    return Container(
      width: double.infinity,
      padding: EdgeInsets.fromLTRB(16, top + 16, 16, bottomPad),
      decoration: const BoxDecoration(
        gradient: LinearGradient(begin: Alignment.topLeft, end: Alignment.bottomRight, colors: [C.g1, C.g2]),
        borderRadius: BorderRadius.vertical(bottom: Radius.circular(28)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(children: [
            if (leading != null) ...[leading!, const SizedBox(width: 12)],
            Expanded(
              child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
                if (eyebrow != null) Text(eyebrow!, style: const TextStyle(color: Colors.white70, fontSize: 12)),
                Text(title, style: const TextStyle(color: Colors.white, fontSize: 17, fontWeight: FontWeight.w700)),
                if (subtitle != null) Text(subtitle!, style: const TextStyle(color: Colors.white70, fontSize: 12)),
              ]),
            ),
            if (trailing != null) trailing!,
          ]),
          if (bottom != null) ...[const SizedBox(height: 14), bottom!],
        ],
      ),
    );
  }
}

class HeaderButton extends StatelessWidget {
  const HeaderButton(this.icon, {super.key, required this.onTap, required this.tooltip});
  final IconData icon;
  final VoidCallback onTap;
  final String tooltip;

  @override
  Widget build(BuildContext context) => Tooltip(
        message: tooltip,
        child: Material(
          color: C.onHeader,
          borderRadius: BorderRadius.circular(12),
          child: InkWell(
            borderRadius: BorderRadius.circular(12),
            onTap: onTap,
            child: SizedBox(width: 38, height: 38, child: Icon(icon, color: Colors.white, size: 20)),
          ),
        ),
      );
}

/// Pil kecil di header (status koneksi, status aktuator).
class HeaderPill extends StatelessWidget {
  const HeaderPill(this.text, {super.key, this.dot, this.onTap});
  final String text;
  final Color? dot;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final pill = Container(
      padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 4),
      decoration: BoxDecoration(color: C.onHeader, borderRadius: BorderRadius.circular(99)),
      child: Row(mainAxisSize: MainAxisSize.min, children: [
        if (dot != null) ...[
          Container(width: 7, height: 7, decoration: BoxDecoration(color: dot, shape: BoxShape.circle)),
          const SizedBox(width: 6),
        ],
        Text(text, style: const TextStyle(color: Colors.white, fontSize: 11.5, fontWeight: FontWeight.w600)),
      ]),
    );
    if (onTap == null) return pill;
    return GestureDetector(onTap: onTap, child: pill);
  }
}

/// Deretan chip pilihan (section, rentang waktu, parameter).
class ChipRow<T> extends StatelessWidget {
  const ChipRow({
    super.key,
    required this.items,
    required this.labelOf,
    required this.value,
    required this.onChanged,
    this.onHeader = false,
    this.onColor,
  });
  final List<T> items;
  final String Function(T) labelOf;
  final T value;
  final ValueChanged<T> onChanged;
  final bool onHeader;
  final Color? onColor;

  @override
  Widget build(BuildContext context) {
    return SingleChildScrollView(
      scrollDirection: Axis.horizontal,
      child: Row(children: [
        for (final it in items)
          Padding(
            padding: const EdgeInsets.only(right: 6),
            child: GestureDetector(
              onTap: () => onChanged(it),
              child: AnimatedContainer(
                duration: const Duration(milliseconds: 150),
                padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 8),
                decoration: BoxDecoration(
                  color: it == value
                      ? (onHeader ? Colors.white : (onColor ?? C.g1))
                      : (onHeader ? C.onHeader : C.card),
                  borderRadius: BorderRadius.circular(99),
                  boxShadow: onHeader || it == value ? null : cardShadow,
                ),
                child: Text(
                  labelOf(it),
                  style: TextStyle(
                    fontSize: 12.5,
                    fontWeight: FontWeight.w600,
                    color: it == value ? (onHeader ? C.g1 : Colors.white) : (onHeader ? Colors.white : C.muted),
                  ),
                ),
              ),
            ),
          ),
      ]),
    );
  }
}

/// Kotak ringkasan satu nilai sensor.
class MetricTile extends StatelessWidget {
  const MetricTile({
    super.key,
    required this.icon,
    required this.value,
    required this.label,
    required this.fg,
    required this.bg,
    this.shadow = false,
    this.onTap,
  });
  final IconData icon;
  final String value, label;
  final Color fg, bg;
  final bool shadow;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final tile = Container(
      padding: const EdgeInsets.symmetric(vertical: 10, horizontal: 6),
      decoration: BoxDecoration(color: bg, borderRadius: BorderRadius.circular(16), boxShadow: shadow ? cardShadow : null),
      child: Column(mainAxisAlignment: MainAxisAlignment.center, children: [
        Icon(icon, color: fg, size: 20),
        const SizedBox(height: 4),
        FittedBox(
          fit: BoxFit.scaleDown,
          child: Text(value, style: const TextStyle(fontSize: 16, fontWeight: FontWeight.w700, fontFeatures: [FontFeature.tabularFigures()])),
        ),
        Text(label, style: const TextStyle(fontSize: 11, color: C.muted)),
      ]),
    );
    if (onTap == null) return tile;
    return GestureDetector(onTap: onTap, child: tile);
  }
}

class SectionTitle extends StatelessWidget {
  const SectionTitle(this.text, {super.key, this.action, this.onAction});
  final String text;
  final String? action;
  final VoidCallback? onAction;

  @override
  Widget build(BuildContext context) => Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [
        Text(text, style: const TextStyle(fontSize: 15, fontWeight: FontWeight.w700)),
        if (action != null)
          GestureDetector(
            onTap: onAction,
            child: Text(action!, style: const TextStyle(color: C.g1, fontWeight: FontWeight.w600, fontSize: 12.5)),
          ),
      ]);
}

void showToast(BuildContext context, String message) {
  final m = ScaffoldMessenger.of(context);
  m.hideCurrentSnackBar();
  m.showSnackBar(SnackBar(
    content: Text(message, textAlign: TextAlign.center, style: const TextStyle(fontWeight: FontWeight.w600)),
    behavior: SnackBarBehavior.floating,
    margin: const EdgeInsets.fromLTRB(32, 0, 32, 100),
    backgroundColor: C.fg,
    shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(12)),
    duration: const Duration(milliseconds: 2200),
  ));
}
