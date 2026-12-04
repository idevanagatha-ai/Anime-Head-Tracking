# Anime Head Privacy Filter (OBS Studio)

> **STATUS: Phase 1. Ini BELUM mengubah kepala menjadi anime.**
> Yang ada sekarang: filter OBS native yang menutup video webcam (fail-closed)
> dan fondasi untuk fase berikutnya. DLL Windows **belum pernah dibuild atau
> dijalankan di OBS** (lihat `docs/TESTING.md`). Jangan dipakai untuk live
> sebelum lolos uji manual di `docs/TESTING.md`.

## Berfungsi di Phase 1 (di kode)

- Filter "Anime Head Privacy Filter" di Webcam > Filters > Effect Filters
- Tutup seluruh frame (default) atau zona kepala tetap
- Mode Solid, Pixelate, Gaussian blur
- Privacy Lock (default, otomatis aktif lagi setelah restart)
- Emergency blur, Temporary Preview, Show Original, plus 3 hotkey
- Status: FPS output filter, CPU/RAM proses OBS, frame tertinggal, status shader

## Belum ada

Kepala/avatar anime, avatar editor, face/eye/mouth tracking, head pose,
segmentasi rambut, hand tracking, deteksi rokok, sensor asap, preset
Lite/Balanced/Quality di UI, source "AnimeCam". Rencana: `docs/ARCHITECTURE.md`.

## Batasan privasi yang penting

Sebuah *filter* OBS hanya melindungi jika filternya berjalan. Webcam asli akan
terlihat jika:

- plugin gagal dimuat (misalnya setelah update atau downgrade OBS),
- filter dimatikan lewat ikon mata, atau dihapus,
- webcam yang sama ditambahkan lewat source lain yang tidak memakai filter ini.

Karena itu: cek preview sebelum menekan Start Streaming. Solusi yang
direncanakan adalah source "AnimeCam" yang menjadi kosong (bukan menampilkan
wajah) jika plugin tidak ada.

## Mulai

1. `docs/INSTALLATION.md`
2. `docs/TESTING.md` (checklist uji manual)
3. `docs/TROUBLESHOOTING.md`, `docs/PERFORMANCE.md`, `docs/MODELS.md`

Lisensi: GPL-2.0-or-later (menautkan ke libobs). Teks lengkap di `LICENSE`.
Semua pemrosesan lokal; kode ini tidak memiliki fungsi jaringan.
