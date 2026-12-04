# Instalasi (Windows 10/11 64-bit, OBS 31 atau lebih baru)

Cek versi OBS dulu: **Help > About**. Plugin harus dibuild untuk versi itu
(atau lebih lama); OBS menolak plugin yang dibuild untuk versi lebih baru.

## Cara A: build di GitHub (tanpa memasang compiler)

1. Buat akun GitHub dan repository baru (boleh private).
2. Unggah seluruh isi folder proyek ini ke repository, **termasuk folder
   `.github`** (folder tersembunyi; GitHub Desktop menyertakannya otomatis).
3. Buka tab **Actions > Build Windows plugin > Run workflow**, isi versi OBS.
4. Setelah centang hijau, unduh *artifact*-nya dan ekstrak.
5. Tutup OBS, buka PowerShell di folder hasil ekstrak, jalankan:
   `powershell -ExecutionPolicy Bypass -File scripts\install.ps1`

Workflow ini belum pernah dijalankan. Jika gagal, kirim log langkah yang merah.
Repository private memakai kuota menit Actions akun Anda.

## Cara B: build di laptop sendiri

1. Pasang Visual Studio Community (atau Build Tools), centang
   **Desktop development with C++**.
2. Pasang CMake 3.22+ (centang "Add to PATH") dan Git.
3. Di folder proyek:

       powershell -ExecutionPolicy Bypass -File scripts\build.ps1
       powershell -ExecutionPolicy Bypass -File scripts\install.ps1

Jika OBS tidak di lokasi standar, tambahkan `-ObsDir "D:\...\obs-studio"`.

## Lokasi pemasangan

| OBS | DLL |
|---|---|
| 33+ | `C:\ProgramData\obs-studio\plugins\anime-head-privacy-filter\anime-head-privacy-filter.dll` |
| 31-32 | `...\plugins\anime-head-privacy-filter\bin\64bit\anime-head-privacy-filter.dll` |

Data ada di `...\anime-head-privacy-filter\data\`. Setelah **update OBS** dari
versi di bawah 33 ke 33+, jalankan `install.ps1` lagi agar layout-nya sesuai.

## Pemakaian pertama (sekali saja)

1. Klik kanan source webcam > **Filters** > di **Effect Filters** klik **+** >
   **Anime Head Privacy Filter**.
2. Layar webcam langsung tertutup penuh. Itu memang perilaku Phase 1.
3. (Opsional) **Settings > Hotkeys**: pasang tombol untuk "Anime Privacy: ...".

OBS menyimpan filter bersama scene collection, jadi aktif lagi saat OBS dibuka.
Filter tidak menempel otomatis ke webcam atau scene collection lain.

## Copot

    powershell -ExecutionPolicy Bypass -File scripts\uninstall.ps1

Setelah dicopot, webcam tampil **tanpa filter**.
