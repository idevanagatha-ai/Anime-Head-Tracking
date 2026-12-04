# Status pengujian

## Sudah diverifikasi (Linux, tanpa OBS dan tanpa Windows)

| Pengujian | Hasil |
|---|---|
| Plugin compile + link terhadap header libobs 31.0.0, 32.0.0, 33.0.3 (g++ 13) | tanpa error/warning |
| `core-tests`: privasi, settings, scheduler, worker thread | 52 cek lulus (juga ASan/UBSan; TSan untuk worker) |
| `filter-tests`: callback filter asli di atas libobs tiruan | 69 cek lulus (juga ASan/UBSan) |
| Kerusakan sengaja pada jalur privasi (3 kasus) | semuanya terdeteksi tes |

Compile 32/33 di Linux memakai shim `simde/x86/sse2.h` -> `emmintrin.h`;
di MSVC x64 libobs memang langsung memakai `emmintrin.h`.

## BELUM diverifikasi

- Compile dengan MSVC di Windows, dan pembuatan `obs.lib`
- Plugin dimuat oleh OBS sungguhan
- Shader `censor.effect` (belum pernah dicompile) dan hasil visualnya
- Skrip PowerShell dan workflow GitHub (belum pernah dijalankan)
- Webcam, performa, kebocoran memori GPU, kestabilan jangka panjang

libobs tiruan hanya membuktikan *apa yang diminta untuk digambar*, bukan
bahwa piksel di layar benar.

## Checklist uji manual (pakai Recording, JANGAN live)

1. [ ] Log OBS berisi `[ahpf] loaded version 0.1.0`, tanpa `censor shader failed`
2. [ ] Filter muncul di Effect Filters; webcam tertutup penuh
3. [ ] Status panel: "Censor shader: loaded"
4. [ ] Pixelate dan Gaussian: wajah tidak dapat dikenali
5. [ ] Zona tetap: posisi dan ukuran sesuai slider
6. [ ] Privacy Lock ON: tombol Preview/Show Original nonaktif
7. [ ] Lock OFF + Preview: video asli muncul lalu tertutup sendiri
8. [ ] Hotkey Emergency dan Lock bekerja
9. [ ] Tutup OBS saat lock OFF, buka lagi: lock ON, video tertutup
10. [ ] Cabut dan pasang lagi webcam: tidak crash, tetap tertutup
11. [ ] Tutup/buka OBS 5x, pindah scene: tidak ada frame wajah yang bocor
        (putar rekaman frame demi frame)
12. [ ] Canvas 16:9 dan 9:16, Virtual Camera, rekaman: semuanya tertutup

15 skenario tracking dari spesifikasi diuji pada fase yang membuat fiturnya.
