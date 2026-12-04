# Troubleshooting

Log OBS: **Help > Log Files > View Current Log**, cari `ahpf` atau nama plugin.
Log installer: `%LOCALAPPDATA%\anime-head-privacy-filter\install.log`.

| Gejala | Penyebab / solusi |
|---|---|
| Filter tidak ada di daftar | Plugin tidak dimuat. Cek log. `compiled with newer libobs` = build ulang untuk versi OBS Anda |
| Filter tidak ada setelah update OBS | Jalankan `install.ps1` lagi (lokasi plugin berubah di OBS 33) |
| Layar tertutup warna gelap | Normal di Phase 1 (belum ada tracking/avatar) |
| Pixelate/Blur tetap solid | Shader gagal. Cari `censor shader failed` di log dan kirim isinya |
| `Access denied` saat install | PowerShell "Run as administrator" |
| Build: `cl`/`vswhere` tidak ditemukan | Pasang "Desktop development with C++" |
| Build: clone gagal | Cek internet; versi OBS beta/RC mungkin tidak punya tag yang cocok |
| Video HDR jadi SDR | Disengaja, agar selalu bisa disensor |

Memulihkan versi lama: salin dari
`%LOCALAPPDATA%\anime-head-privacy-filter\backups\`.
