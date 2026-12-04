# Performa

**Belum ada angka terukur.** Plugin belum dijalankan di OBS.

Desain Phase 1:
- Solid seluruh frame (default): satu quad, tanpa menyalin frame.
- Mode lain: input dirender sekali per tick ke texture GPU, diperkecil
  bertahap, lalu (Gaussian) 4 pass blur pada texture kecil. Tidak ada salinan
  ke CPU, tidak ada thread tambahan.

Disiapkan untuk Phase 2 (sudah diuji, belum dipakai filter):
- `InferenceWorker`: satu thread, maksimal satu frame; sisanya dilewati.
- `FrameScheduler`: Lite 9, Balanced 13, Quality 19 FPS; turun otomatis saat
  latensi tinggi (minimum 4), naik perlahan saat longgar.

Status panel menampilkan CPU/RAM **seluruh proses OBS**, bukan plugin saja.
Untuk biaya plugin, bandingkan angka dengan filter aktif dan nonaktif
(jangan sambil live: filter nonaktif menampilkan wajah).
