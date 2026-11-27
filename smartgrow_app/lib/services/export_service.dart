import 'dart:io';
import 'dart:typed_data';

import 'package:intl/intl.dart';
import 'package:path_provider/path_provider.dart';
import 'package:pdf/pdf.dart';
import 'package:pdf/widgets.dart' as pw;
import 'package:share_plus/share_plus.dart';

import '../models.dart';

class ExportResult {
  const ExportResult({required this.file, required this.savedPath, required this.isPublicDownload});
  final File file;
  final String savedPath;
  final bool isPublicDownload;
}

class ExportService {
  /// Menghasilkan isi teks CSV dari data riwayat sensor.
  static String generateCsvString(List<HistoryPoint> data, String rangeLabel, String sectionName) {
    final b = StringBuffer();
    b.writeln('# ==============================================================');
    b.writeln('# LAPORAN RIWAYAT DATA SENSOR SMARTGROW IOT VERTICAL GARDEN');
    b.writeln('# Tugas Akhir: Pandya Arsa Bisma (NIM: 21060122140169)');
    b.writeln('# Departemen Teknik Elektro - Universitas Diponegoro Semarang');
    b.writeln('# Unit / Sektor: $sectionName');
    b.writeln('# Rentang Waktu: $rangeLabel');
    b.writeln('# Waktu Ekspor : ${DateFormat("EEEE, d MMMM yyyy HH:mm:ss", "id_ID").format(DateTime.now())}');
    b.writeln('# ==============================================================');
    b.writeln('No,Waktu,Suhu_Celsius,Kelembapan_Udara_Persen,Kelembapan_Tanah_Persen,pH,TDS_PPM,Status_Tanah');

    int no = 1;
    for (final r in data) {
      if (r.temp == 0 && r.soil == 0 && r.ph == 0) continue;
      final st = r.soil < 40 ? 'Kering' : (r.soil > 70 ? 'Basah' : 'Optimal');
      b.writeln([
        no++,
        '"${r.full}"',
        r.temp.toStringAsFixed(1),
        r.hum.toStringAsFixed(0),
        r.soil.toStringAsFixed(1),
        r.ph.toStringAsFixed(2),
        r.tds.toStringAsFixed(0),
        st,
      ].join(','));
    }
    return b.toString();
  }

  /// Menentukan direktori penyimpanan terbaik pada handphone.
  static Future<(Directory, bool)> _getBestStorageDirectory() async {
    if (Platform.isAndroid) {
      // Prioritas 1: Folder publik /storage/emulated/0/Download
      final publicDownload = Directory('/storage/emulated/0/Download');
      if (await publicDownload.exists()) {
        final smartGrowFolder = Directory('${publicDownload.path}/SmartGrow');
        if (!await smartGrowFolder.exists()) {
          try {
            await smartGrowFolder.create(recursive: true);
            return (smartGrowFolder, true);
          } catch (_) {
            return (publicDownload, true);
          }
        }
        return (smartGrowFolder, true);
      }

      // Prioritas 2: External storage downloads
      try {
        final extDirs = await getExternalStorageDirectories(type: StorageDirectory.downloads);
        if (extDirs != null && extDirs.isNotEmpty) {
          return (extDirs.first, true);
        }
      } catch (_) {}

      // Prioritas 3: External files dir
      final ext = await getExternalStorageDirectory();
      if (ext != null) return (ext, false);
    }

    // Default: App documents directory
    final doc = await getApplicationDocumentsDirectory();
    return (doc, false);
  }

  /// Menyimpan file CSV ke penyimpanan HP dan membuka opsi Share / Save.
  static Future<ExportResult> exportCsv({
    required List<HistoryPoint> data,
    required String rangeLabel,
    required String sectionName,
    bool openShareSheet = true,
  }) async {
    final csvContent = generateCsvString(data, rangeLabel, sectionName);
    final (dir, isPublic) = await _getBestStorageDirectory();
    final timestamp = DateFormat('yyyyMMdd_HHmmss').format(DateTime.now());
    final fileName = 'SmartGrow_${rangeLabel}_$timestamp.csv';
    final file = File('${dir.path}/$fileName');
    await file.writeAsString(csvContent, flush: true);

    if (openShareSheet) {
      await Share.shareXFiles(
        [XFile(file.path, mimeType: 'text/csv', name: fileName)],
        text: 'Laporan Riwayat Data Sensor SmartGrow ($rangeLabel) - $sectionName',
        subject: 'Ekspor Data CSV SmartGrow',
      );
    }

    return ExportResult(file: file, savedPath: file.path, isPublicDownload: isPublic);
  }

  /// Menghasilkan file PDF resmi dengan tabel dan statistik ringkasan.
  static Future<ExportResult> exportPdf({
    required List<HistoryPoint> data,
    required String rangeLabel,
    required String sectionName,
    bool openShareSheet = true,
  }) async {
    final pdf = pw.Document();
    final now = DateTime.now();
    final dateStr = DateFormat("EEEE, d MMMM yyyy HH:mm:ss", "id_ID").format(now);

    final valid = data.where((r) => r.temp > 0 || r.soil > 0 || r.ph > 0).toList();
    final double avgTemp = valid.isEmpty ? 0 : valid.map((e) => e.temp).reduce((a, b) => a + b) / valid.length;
    final double avgHum = valid.isEmpty ? 0 : valid.map((e) => e.hum).reduce((a, b) => a + b) / valid.length;
    final double avgSoil = valid.isEmpty ? 0 : valid.map((e) => e.soil).reduce((a, b) => a + b) / valid.length;
    final double avgPh = valid.isEmpty ? 0 : valid.map((e) => e.ph).reduce((a, b) => a + b) / valid.length;
    final double avgTds = valid.isEmpty ? 0 : valid.map((e) => e.tds).reduce((a, b) => a + b) / valid.length;

    final primaryGreen = PdfColor.fromHex('1D7032');
    final secondaryGreen = PdfColor.fromHex('46A64F');
    final darkForest = PdfColor.fromHex('10281A');
    final softBg = PdfColor.fromHex('F3F7F4');

    pdf.addPage(
      pw.MultiPage(
        pageFormat: PdfPageFormat.a4,
        margin: const pw.EdgeInsets.all(28),
        build: (context) => [
          // Header Dokumen Laporan
          pw.Container(
            padding: const pw.EdgeInsets.all(14),
            decoration: pw.BoxDecoration(
              color: primaryGreen,
              borderRadius: pw.BorderRadius.circular(10),
            ),
            child: pw.Row(
              mainAxisAlignment: pw.MainAxisAlignment.spaceBetween,
              crossAxisAlignment: pw.CrossAxisAlignment.center,
              children: [
                pw.Column(
                  crossAxisAlignment: pw.CrossAxisAlignment.start,
                  children: [
                    pw.Text('SMARTGROW IOT VERTICAL GARDEN', style: pw.TextStyle(color: PdfColors.white, fontWeight: pw.FontWeight.bold, fontSize: 16)),
                    pw.SizedBox(height: 3),
                    pw.Text('Laporan Riwayat Data Sensor ($rangeLabel)', style: const pw.TextStyle(color: PdfColors.white, fontSize: 11)),
                  ],
                ),
                pw.Container(
                  padding: const pw.EdgeInsets.symmetric(horizontal: 8, vertical: 4),
                  decoration: pw.BoxDecoration(color: secondaryGreen, borderRadius: pw.BorderRadius.circular(6)),
                  child: pw.Text('RESMI / FINAL', style: pw.TextStyle(color: PdfColors.white, fontWeight: pw.FontWeight.bold, fontSize: 9)),
                ),
              ],
            ),
          ),
          pw.SizedBox(height: 12),

          // Informasi Metadata
          pw.Container(
            padding: const pw.EdgeInsets.all(10),
            decoration: pw.BoxDecoration(
              color: softBg,
              borderRadius: pw.BorderRadius.circular(8),
              border: pw.Border.all(color: PdfColors.grey300),
            ),
            child: pw.Row(
              mainAxisAlignment: pw.MainAxisAlignment.spaceBetween,
              children: [
                pw.Column(
                  crossAxisAlignment: pw.CrossAxisAlignment.start,
                  children: [
                    pw.Text('Unit Sistem: $sectionName', style: pw.TextStyle(fontWeight: pw.FontWeight.bold, fontSize: 10, color: darkForest)),
                    pw.SizedBox(height: 2),
                    pw.Text('Waktu Cetak: $dateStr', style: const pw.TextStyle(fontSize: 9, color: PdfColors.grey700)),
                  ],
                ),
                pw.Column(
                  crossAxisAlignment: pw.CrossAxisAlignment.end,
                  children: [
                    pw.Text('Pandya Arsa Bisma · NIM: 21060122140169', style: pw.TextStyle(fontWeight: pw.FontWeight.bold, fontSize: 9, color: darkForest)),
                    pw.SizedBox(height: 2),
                    pw.Text('Departemen Teknik Elektro - Universitas Diponegoro', style: const pw.TextStyle(fontSize: 8.5, color: PdfColors.grey700)),
                  ],
                ),
              ],
            ),
          ),
          pw.SizedBox(height: 14),

          // Ringkasan Rata-Rata Parameter
          pw.Text('Ringkasan Rata-Rata Sensor', style: pw.TextStyle(fontWeight: pw.FontWeight.bold, fontSize: 12, color: darkForest)),
          pw.SizedBox(height: 6),
          pw.Row(
            children: [
              _pdfStatCard('Suhu Udara', '${avgTemp.toStringAsFixed(1)} °C', PdfColors.red800),
              pw.SizedBox(width: 6),
              _pdfStatCard('Kelembapan Udara', '${avgHum.toStringAsFixed(0)} %', PdfColors.blue800),
              pw.SizedBox(width: 6),
              _pdfStatCard('Kelembapan Tanah', '${avgSoil.toStringAsFixed(1)} %', primaryGreen),
              pw.SizedBox(width: 6),
              _pdfStatCard('Kadar pH', avgPh.toStringAsFixed(2), PdfColors.purple800),
              pw.SizedBox(width: 6),
              _pdfStatCard('TDS Nutrisi', '${avgTds.toStringAsFixed(0)} ppm', PdfColors.orange800),
            ],
          ),
          pw.SizedBox(height: 16),

          // Tabel Rincian Data Historis
          pw.Text('Rincian Data Log Historis (${valid.length} Titik Data)', style: pw.TextStyle(fontWeight: pw.FontWeight.bold, fontSize: 12, color: darkForest)),
          pw.SizedBox(height: 6),
          pw.TableHelper.fromTextArray(
            headers: ['No', 'Waktu Pengukuran', 'Suhu', 'RH Udara', 'Kelembapan Tanah', 'pH', 'TDS', 'Status Media'],
            data: List.generate(valid.length, (index) {
              final r = valid[index];
              final status = r.soil < 40 ? 'Kering' : (r.soil > 70 ? 'Basah' : 'Optimal');
              return [
                '${index + 1}',
                r.full,
                '${r.temp.toStringAsFixed(1)}°C',
                '${r.hum.toStringAsFixed(0)}%',
                '${r.soil.toStringAsFixed(1)}%',
                r.ph.toStringAsFixed(2),
                '${r.tds.toStringAsFixed(0)} ppm',
                status,
              ];
            }),
            headerStyle: pw.TextStyle(color: PdfColors.white, fontWeight: pw.FontWeight.bold, fontSize: 8.5),
            headerDecoration: pw.BoxDecoration(color: primaryGreen),
            rowDecoration: const pw.BoxDecoration(border: pw.Border(bottom: pw.BorderSide(color: PdfColors.grey300, width: 0.5))),
            cellStyle: const pw.TextStyle(fontSize: 8),
            cellAlignment: pw.Alignment.center,
            cellAlignments: {
              0: pw.Alignment.center,
              1: pw.Alignment.centerLeft,
            },
            cellPadding: const pw.EdgeInsets.symmetric(horizontal: 4, vertical: 3.5),
          ),
          pw.SizedBox(height: 16),
          pw.Text('* Data ini diambil secara otomatis dari sistem SmartGrow IoT Vertical Garden melalui Firebase RTDB.', style: const pw.TextStyle(fontSize: 8, color: PdfColors.grey600)),
        ],
      ),
    );

    final (dir, isPublic) = await _getBestStorageDirectory();
    final timestamp = DateFormat('yyyyMMdd_HHmmss').format(now);
    final fileName = 'SmartGrow_Laporan_${rangeLabel}_$timestamp.pdf';
    final file = File('${dir.path}/$fileName');
    final Uint8List bytes = await pdf.save();
    await file.writeAsBytes(bytes, flush: true);

    if (openShareSheet) {
      await Share.shareXFiles(
        [XFile(file.path, mimeType: 'application/pdf', name: fileName)],
        text: 'Dokumen Laporan Riwayat Sensor SmartGrow ($rangeLabel) - $sectionName',
        subject: 'Laporan PDF SmartGrow IoT',
      );
    }

    return ExportResult(file: file, savedPath: file.path, isPublicDownload: isPublic);
  }

  static pw.Widget _pdfStatCard(String label, String value, PdfColor color) {
    return pw.Expanded(
      child: pw.Container(
        padding: const pw.EdgeInsets.symmetric(horizontal: 6, vertical: 8),
        decoration: pw.BoxDecoration(
          color: PdfColors.white,
          borderRadius: pw.BorderRadius.circular(6),
          border: pw.Border.all(color: PdfColors.grey300),
        ),
        child: pw.Column(
          crossAxisAlignment: pw.CrossAxisAlignment.center,
          children: [
            pw.Text(label, style: const pw.TextStyle(fontSize: 7.5, color: PdfColors.grey700), textAlign: pw.TextAlign.center),
            pw.SizedBox(height: 3),
            pw.Text(value, style: pw.TextStyle(fontSize: 10, fontWeight: pw.FontWeight.bold, color: color)),
          ],
        ),
      ),
    );
  }
}
