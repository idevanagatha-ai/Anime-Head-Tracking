# Model AI: hasil riset (3-4 Desember 2026)

Belum ada model yang disertakan atau diunduh. Cek ulang lisensi pada file yang
benar-benar diunduh sebelum dipakai atau didistribusikan.

| Kebutuhan | Kandidat | Lisensi menurut halaman sumber | Catatan |
|---|---|---|---|
| Deteksi wajah | https://huggingface.co/opencv/face_detection_yunet | MIT | ONNX |
| Rambut/kepala | https://huggingface.co/litert-community/MediaPipe-ImageSegmenter-Selfie-Multiclass | Apache-2.0 | TFLite 256x256; kelas hair, face-skin, body-skin, clothes. Perlu konversi ke ONNX. Berat: sekitar 218 ms CPU di Pixel 6 menurut Google |
| Tangan (21 titik) | https://huggingface.co/opencv/handpose_estimation_mediapipe | Apache-2.0 | ONNX 4,1 MB; perlu juga model palm detection |
| 478 landmark + blendshape | MediaPipe Face Landmarker | **Belum terkonfirmasi** | Konversi ONNX pihak ketiga harus dicek satu per satu. Pertanyaan lisensi di forum Google belum terjawab: https://discuss.ai.google.dev/t/mediapipe-face-landmarker-license-coverage-and-third-party-hosting-clarification/197824 |
| Rokok | **Belum ada yang layak** | - | lihat di bawah |
| Asap rokok | **Tidak ada yang dipilih** | - | pakai zona plume yang mengikuti tangan/rokok |

## Rokok

- COCO standar tidak punya kelas rokok.
- https://github.com/umutalperencengiz/cigarette-small-object-detection punya
  `cigarette_yolo11n.onnx`, tetapi halamannya **tidak menyatakan lisensi**,
  jadi tidak boleh dianggap bebas dipakai. YOLO11 (Ultralytics) umumnya AGPL-3.0
  (dari pengetahuan umum, tidak dicek ulang).
- Dataset di Roboflow Universe ada; lisensi dan mutunya harus dicek per dataset.

Rencana: fallback tangan-dekat-mulut + impor model ONNX eksternal; opsi melatih
model sendiri dari dataset yang lisensinya jelas. Deteksi rokok yang kecil dan
sering tertutup jari **tidak akan pernah 100%**.

## Runtime

Windows ML (Windows App SDK) mendukung Windows 10 1809+; CPU dan DirectML
tersedia di semua versi yang didukung, execution provider khusus perlu
Windows 11 24H2. DirectML diberi label "legacy".
Sumber: https://learn.microsoft.com/en-us/windows/ai/new-windows-ml/overview dan
https://learn.microsoft.com/en-us/windows/ai/new-windows-ml/supported-execution-providers
