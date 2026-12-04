# Arsitektur

    OBS graphics thread                         worker thread (Phase 2+)
    video_render ── capture ── readback kecil ──> InferenceWorker
         │                                           │ landmark, mask, tangan
         │<────────────── hasil terakhir ────────────┘
    PrivacyManager.decide() -> Cover | Avatar | Original
         │
    CensorEngine / AvatarRenderer

Aturan: setelah instance filter ada, tidak ada jalur kegagalan yang
menggambar input asli.

## Ada sekarang

| File | Isi |
|---|---|
| `plugin-main.cpp`, `anime-filter.cpp` | integrasi OBS |
| `censor-engine.cpp`, `censor-math.cpp`, `data/shaders/censor.effect` | sensor GPU |
| `privacy-manager.cpp` | state fail-closed |
| `performance-manager.cpp`, `inference-worker.hpp` | penjadwalan inference |
| `settings.cpp` | validasi pengaturan |

## Akan ditambahkan (file belum dibuat)

| Fase | File | Titik sambung |
|---|---|---|
| 2 | `face-tracker`, `head-pose`, smoothing, readback frame | `capture()` memberi frame; hasil memanggil `PrivacyManager::on_face` |
| 3 | `avatar-rig`, `avatar-renderer`, aset avatar, editor | `Output::Avatar`, argumen `avatar_available` |
| 4 | `head-segmentation` | mask untuk compositing |
| 5 | `hand-tracker` | worker yang sama, dijadwalkan bergantian |
| 6 | `cigarette-detector`, `smoke-detector` | area tambahan untuk `CensorEngine` |
| 7 | preset di UI, performance monitor lengkap | `FrameScheduler` |
| 8 | penyempurnaan privasi, source "AnimeCam" | `PrivacyManager` |
| 9 | uji lengkap, installer | |

`CensorEngine` saat ini menangani satu area; Phase 6 perlu beberapa area.
Hold 600 ms di `PrivacyManager` berlaku untuk pose avatar; blur pada posisi
wajah terakhir (perkiraan) dibuat di Phase 2.
