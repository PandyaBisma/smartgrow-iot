import 'dart:math';

import 'package:flutter/material.dart';

import '../models.dart';
import '../theme.dart';

void _text(Canvas c, String s, Offset o, {double size = 9, Color color = C.muted, FontWeight weight = FontWeight.w400, TextAlign align = TextAlign.left}) {
  final tp = TextPainter(
    text: TextSpan(text: s, style: TextStyle(fontSize: size, color: color, fontWeight: weight)),
    textDirection: TextDirection.ltr,
  )..layout();
  final dx = switch (align) { TextAlign.center => o.dx - tp.width / 2, TextAlign.right => o.dx - tp.width, _ => o.dx };
  tp.paint(c, Offset(dx, o.dy));
}

void _tooltip(Canvas c, String s, double cx, double top, double maxX) {
  final tp = TextPainter(
    text: TextSpan(text: s, style: const TextStyle(fontSize: 10, color: Colors.white, fontWeight: FontWeight.w700)),
    textDirection: TextDirection.ltr,
  )..layout();
  final w = tp.width + 14;
  final x = cx.clamp(w / 2, maxX - w / 2).toDouble();
  final rect = RRect.fromRectAndRadius(Rect.fromLTWH(x - w / 2, max(2.0, top), w, 19), const Radius.circular(6));
  c.drawRRect(rect, Paint()..color = C.nav);
  tp.paint(c, Offset(x - tp.width / 2, rect.top + 4));
}

/// Grafik batang riwayat. Ketuk batang untuk memilihnya.
class BarChart extends StatelessWidget {
  const BarChart({super.key, required this.values, required this.labels, required this.selected, required this.metric, required this.onSelect});
  final List<double> values;
  final List<String> labels;
  final int selected;
  final Metric metric;
  final ValueChanged<int> onSelect;

  static const double _left = 34, _right = 6;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(builder: (context, box) {
      final w = box.maxWidth;
      return GestureDetector(
        onTapDown: (d) {
          final bw = (w - _left - _right) / values.length;
          final i = ((d.localPosition.dx - _left) / bw).floor();
          if (i >= 0 && i < values.length) onSelect(i);
        },
        child: Semantics(
          label: 'Grafik batang ${metric.label}',
          child: CustomPaint(size: Size(w, 170), painter: _BarPainter(values, labels, selected, metric)),
        ),
      );
    });
  }
}

class _BarPainter extends CustomPainter {
  _BarPainter(this.v, this.labels, this.sel, this.m);
  final List<double> v;
  final List<String> labels;
  final int sel;
  final Metric m;

  @override
  void paint(Canvas c, Size s) {
    const l = BarChart._left, r = BarChart._right, t = 28.0, b = 22.0;
    final n = v.length;
    if (n == 0) return;
    final mn = v.reduce(min), mx = v.reduce(max);
    final rg = max(mx - mn, 0.0001);
    var lo = mn - rg * 0.9;
    final hi = mx + rg * 0.15;
    if (m == Metric.soil || m == Metric.hum) lo = max(0, lo);
    double y(double val) => t + (s.height - t - b) * (1 - (val - lo) / (hi - lo));
    final bw = (s.width - l - r) / n;

    final grid = Paint()..color = C.line..strokeWidth = 1;
    for (final val in [lo, (lo + hi) / 2, hi]) {
      final yy = y(val);
      c.drawLine(Offset(l, yy), Offset(s.width - r, yy), grid);
      _text(c, fmt(val, m == Metric.ph ? 1 : 0), Offset(l - 5, yy - 5), align: TextAlign.right);
    }
    final step = (n / 6).ceil();
    for (var i = 0; i < n; i++) {
      final x = l + i * bw + bw * 0.19, w = bw * 0.62, yy = y(v[i]);
      c.drawRRect(
        RRect.fromRectAndRadius(Rect.fromLTRB(x, yy, x + w, s.height - b), const Radius.circular(3)),
        Paint()..color = i == sel ? C.g1 : C.barSoft,
      );
      if (i % step == 0) _text(c, labels[i], Offset(x + w / 2, s.height - 15), align: TextAlign.center);
    }
    final cx = l + sel * bw + bw / 2;
    _tooltip(c, '${fmt(v[sel], m.decimals)}${m.unit}', cx, y(v[sel]) - 26, s.width - r);
  }

  @override
  bool shouldRepaint(_BarPainter o) => o.v != v || o.sel != sel || o.m != m;
}

/// Grafik garis suhu 24 jam dengan titik "Kini" di ujung kanan.
class LineChart extends StatelessWidget {
  const LineChart({super.key, required this.values, required this.labels});
  final List<double> values;
  final List<String> labels;

  @override
  Widget build(BuildContext context) => LayoutBuilder(
        builder: (context, box) => Semantics(
          label: 'Grafik suhu 24 jam',
          child: CustomPaint(size: Size(box.maxWidth, 150), painter: _LinePainter(values, labels)),
        ),
      );
}

class _LinePainter extends CustomPainter {
  _LinePainter(this.v, this.labels);
  final List<double> v;
  final List<String> labels;

  @override
  void paint(Canvas c, Size s) {
    const l = 30.0, r = 12.0, t = 24.0, b = 22.0;
    final n = v.length;
    if (n < 2) return;
    final mn = v.reduce(min), mx = v.reduce(max);
    final rg = max(mx - mn, 0.5);
    final lo = mn - rg * 0.25, hi = mx + rg * 0.25;
    double x(int i) => l + (s.width - l - r) * i / (n - 1);
    double y(double val) => t + (s.height - t - b) * (1 - (val - lo) / (hi - lo));

    final grid = Paint()..color = C.line..strokeWidth = 1;
    for (final val in [lo, (lo + hi) / 2, hi]) {
      c.drawLine(Offset(l, y(val)), Offset(s.width - r, y(val)), grid);
      _text(c, fmt(val, 0), Offset(l - 5, y(val) - 5), align: TextAlign.right);
    }
    final line = Path()..moveTo(x(0), y(v[0]));
    for (var i = 1; i < n; i++) {
      line.lineTo(x(i), y(v[i]));
    }
    final area = Path.from(line)
      ..lineTo(x(n - 1), s.height - b)
      ..lineTo(x(0), s.height - b)
      ..close();
    c.drawPath(
      area,
      Paint()
        ..shader = const LinearGradient(begin: Alignment.topCenter, end: Alignment.bottomCenter, colors: [Color(0x5946A64F), Color(0x0046A64F)])
            .createShader(Rect.fromLTWH(0, t, s.width, s.height - t - b)),
    );
    c.drawPath(line, Paint()..color = C.g1..style = PaintingStyle.stroke..strokeWidth = 2.4..strokeJoin = StrokeJoin.round..strokeCap = StrokeCap.round);

    final ex = x(n - 1), ey = y(v[n - 1]);
    c.drawCircle(Offset(ex, ey), 5, Paint()..color = C.card);
    c.drawCircle(Offset(ex, ey), 5, Paint()..color = C.g1..style = PaintingStyle.stroke..strokeWidth = 2.5);
    _tooltip(c, '${fmt(v[n - 1], 1)}°C', ex - 20, ey - 26, s.width - 2);
    for (final i in [0, 5, 10, 15, 20]) {
      if (i < labels.length) _text(c, labels[i], Offset(x(i), s.height - 15), align: TextAlign.center);
    }
    _text(c, 'Kini', Offset(ex, s.height - 15), color: C.g1, weight: FontWeight.w700, align: TextAlign.right);
  }

  @override
  bool shouldRepaint(_LinePainter o) => o.v != v;
}

/// Gauge melingkar kelembapan tanah.
class RingGauge extends StatelessWidget {
  const RingGauge({super.key, required this.percent, required this.color});
  final double percent;
  final Color color;

  @override
  Widget build(BuildContext context) => SizedBox(
        width: 96,
        height: 96,
        child: Stack(alignment: Alignment.center, children: [
          CustomPaint(size: const Size(96, 96), painter: _RingPainter(percent / 100, color)),
          Text('${percent.round()}%', style: const TextStyle(fontSize: 22, fontWeight: FontWeight.w800)),
        ]),
      );
}

class _RingPainter extends CustomPainter {
  _RingPainter(this.f, this.color);
  final double f;
  final Color color;

  @override
  void paint(Canvas c, Size s) {
    final rect = Rect.fromCircle(center: s.center(Offset.zero), radius: 38);
    final base = Paint()..color = C.soft..style = PaintingStyle.stroke..strokeWidth = 9;
    c.drawArc(rect, 0, 2 * pi, false, base);
    c.drawArc(rect, -pi / 2, 2 * pi * f.clamp(0.0, 1.0), false, Paint()..color = color..style = PaintingStyle.stroke..strokeWidth = 9..strokeCap = StrokeCap.round);
  }

  @override
  bool shouldRepaint(_RingPainter o) => o.f != f || o.color != color;
}
