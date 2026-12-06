# Sistem Antrean Pemesanan Makanan Cafet Kampus

Aplikasi desktop offline untuk mengelola antrean pesanan kafetaria dengan
**struktur data Queue (FIFO)**. Logika ditulis dengan **C++**, tampilan dengan
**HTML/CSS/JS** yang dibuka di jendela **webview**, dan data disimpan di **SQLite**.

Pelanggan bisa memesan lewat HP selama satu jaringan Wi-Fi dengan komputer kasir
(tanpa internet). Kasir memproses pesanan sesuai urutan masuk.

## Fitur

- **Menu diisi manual** oleh kasir lewat halaman *Kelola menu* (tambah, ubah harga, sembunyikan, hapus).
- **Toko buka/tutup**: nomor antrean **mulai dari 1** setiap toko dibuka. Saat toko tutup, pelanggan tidak bisa memesan.
- Pesanan masuk mendapat nomor antrean otomatis.
- Kasir melihat tiga daftar: **menunggu**, **sedang diproses**, dan **selesai terakhir**.
- Pesanan diproses berdasarkan urutan masuk (**FIFO**), dengan tombol *Proses berikutnya*.
- Pesanan juga **diselesaikan sesuai urutan diproses**: hanya yang pertama diproses yang tombol *Selesai*-nya aktif.
- Pelanggan memesan dari HP dan memantau status pesanannya sendiri
  (menunggu, sedang disiapkan, selesai, plus jumlah pesanan di depannya).
- Kasir juga bisa menambah pesanan langsung (pelanggan yang datang ke konter).
- Data tersimpan di SQLite, jadi **antrean tidak hilang** saat aplikasi ditutup.
- Di Windows aplikasi berjalan tanpa jendela terminal (aplikasi GUI).
- Kode QR alamat pelanggan (dibuat offline) di halaman kasir.
- **Pembaruan otomatis**: aplikasi memeriksa versi baru di latar belakang (diam jika offline),
  lalu kasir tinggal menekan *Perbarui sekarang*.

## Cara kerja

```
HP pelanggan --Wi-Fi--> http://192.168.x.x:8080/pesan.html --+
                                                             |
Jendela webview kasir --> http://127.0.0.1:8080/kasir.html --+--> Server C++ --> Antrean (std::deque)
                                                                        |
                                                                        +--> SQLite (antrean.db)
```

Aplikasi C++ menjalankan server HTTP kecil (cpp-httplib). Server menyajikan folder
`ui/` dan API JSON. Jendela webview hanya membuka `kasir.html` dari server itu,
sehingga kasir dan pelanggan memakai jalur logika yang sama.

## Struktur folder

```
cafetaria-queue/
├── CMakeLists.txt
├── src/
│   ├── main.cc        # titik masuk: opsi, server, jendela webview
│   ├── models.h       # struct Pesanan, ItemPesanan, MenuItem, Status
│   ├── antrean.h/.cc  # INTI TUGAS: Queue FIFO di memori (tanpa I/O)
│   ├── database.h/.cc # SQLite: tabel, migrasi, simpan/baca pesanan
│   ├── layanan.h/.cc  # menggabungkan Antrean + Database, aman antar-thread (mutex)
│   ├── server.h/.cc   # rute HTTP/API
│   ├── updater.h/.cc  # pembaruan otomatis (version.json, unduh, pasang)
│   ├── sha256.h/.cc   # SHA-256 untuk memeriksa keutuhan installer
│   ├── config.h.in    # versi + alamat update, diisi CMake
│   └── util.h/.cc     # lokasi folder, alamat IP, fungsi bantu
├── installer/
│   ├── cafetaria.iss          # skrip Inno Setup
│   ├── build-installer.bat    # build Release + installer + dist\version.json
│   └── redist/                # (opsional) taruh vc_redist.x64.exe di sini
└── ui/
    ├── kasir.html     # halaman kasir (dibuka di jendela webview)
    ├── menu.html      # kelola menu (khusus komputer kasir)
    ├── pesan.html     # halaman pesan (pelanggan dan kasir)
    ├── status.html    # halaman status pesanan (pelanggan)
    ├── css/style.css
    └── js/
        ├── common.js  # fungsi bantu: api(), h(), rupiah()
        ├── kasir.js, menu.js, pesan.js, status.js
        └── vendor/qrcode.js   # library QR (MIT), disimpan lokal agar offline
```

## Konsep Queue di kode

| Konsep di dokumen tugas | Lokasi di kode |
|---|---|
| Tambah pesanan (enqueue) | `Antrean::masuk()` memakai `push_back` pada `std::deque` |
| Proses pesanan (dequeue) | `Antrean::prosesBerikutnya()` memakai `front` dan `pop_front` |
| Tampilkan antrean | `GET /api/antrean`, ditampilkan `kasir.js` |
| Pesanan selesai dihapus dari antrean | `Antrean::selesaikan()`; daftar `diproses_` juga `std::deque` dan hanya `front()` yang boleh selesai |
| Nomor antrean otomatis | kolom `no_antrean`, dihitung per sesi toko (mulai dari 1 tiap toko dibuka) |
| Keluar dari program | tutup jendela (server berhenti otomatis) |

`std::deque` dipakai, bukan `std::queue`, karena `std::queue` tidak bisa dibaca
satu per satu sehingga tidak bisa dipakai untuk menampilkan seluruh daftar antrean.

## Prasyarat

| | Windows | Linux (Debian/Ubuntu) | macOS |
|---|---|---|---|
| Compiler | Visual Studio Build Tools (workload "Desktop development with C++") atau MSYS2 MinGW | `build-essential` | Xcode Command Line Tools |
| Lainnya | CMake 3.16+, Git, **WebView2 Runtime** (biasanya sudah ada di Windows 10/11) | `cmake git pkg-config libwebkit2gtk-4.1-dev libgtk-3-dev` | CMake, Git |

Saat konfigurasi pertama, CMake mengunduh dependensi dari GitHub (cpp-httplib,
nlohmann/json, SQLiteCpp, webview), jadi butuh internet **hanya saat build**.
Aplikasi hasil build berjalan offline.

## Build dan jalankan

```bash
cmake -S . -B build
cmake --build build --config Release
```

Hasil build (folder `ui/` otomatis disalin di samping program):

- Windows (Visual Studio): `build\Release\cafetaria.exe`
- Windows (MinGW/Ninja), Linux, macOS: `build/cafetaria`

Di Windows program dibangun sebagai **aplikasi GUI** (tanpa jendela terminal). Pesan galat tampil sebagai
kotak dialog, dan catatan kejadian ditulis ke `aplikasi.log` di folder data. Untuk debugging dengan konsol:

```
cmake -S . -B build -DSHOW_CONSOLE=ON
```

Hanya server tanpa jendela (berguna untuk mengembangkan UI lewat browser):

```bash
cmake -S . -B build -DENABLE_WEBVIEW=OFF
```

### Opsi program

| Opsi | Fungsi |
|---|---|
| `--port N` | port server (default 8080) |
| `--data-dir PATH` | folder database (default: folder data pengguna) |
| `--ui-dir PATH` | folder `ui/` (default: dicari otomatis) |
| `--update-url URL` | alamat `version.json` (menimpa nilai bawaan saat build) |
| `--no-update` | matikan pemeriksaan pembaruan |
| `--no-window` | jalankan server saja, buka lewat browser |
| `--debug` | aktifkan DevTools di jendela (klik kanan, Inspect) |
| `--version` | cetak nomor versi lalu keluar |

Tips mengembangkan UI: jalankan `cafetaria --no-window --ui-dir ./ui`, buka
`http://127.0.0.1:8080/kasir.html` di browser, lalu tekan F5 setiap selesai mengedit
file di `ui/` (tanpa build ulang).

## Membuat installer (Windows)

Hasilnya satu file `dist\CafetariaQueue-Setup.exe` yang berisi program dan folder `ui/`.
Penerima cukup klik dua kali: program terpasang per-pengguna di
`%LOCALAPPDATA%\Programs\CafetariaQueue` (tanpa hak admin), shortcut Start Menu dibuat,
dan program muncul di *Settings > Apps* sehingga bisa di-uninstall.

1. Pasang **Inno Setup** (gratis untuk penggunaan non-komersial) dari jrsoftware.org.
   Skrip ini cocok untuk Inno Setup 6.3 ke atas dan Inno Setup 7.
2. Konfigurasi dan bangun versi **Release** (bukan Debug):
   ```
   cmake -S . -B build -G "Visual Studio 18 2026" -DUPDATE_URL=https://alamat-anda/version.json
   cmake --build build --config Release
   ```
   (`-DUPDATE_URL` boleh dihilangkan jika belum memakai pembaruan otomatis; lihat bagian berikutnya.)
3. (Opsional, disarankan) Unduh `vc_redist.x64.exe` dari https://aka.ms/vc14/vc_redist.x64.exe
   dan taruh di `installer\redist\`. Installer akan ikut membawanya supaya program jalan
   di komputer yang belum punya Visual C++ Runtime. Tanpa file ini, installer tetap jadi.
4. Jalankan `installer\build-installer.bat`, atau buka `installer\cafetaria.iss` di Inno Setup
   lalu tekan Compile (Ctrl+F9).

Hasilnya ada di `dist\CafetariaQueue-Setup.exe`. File batch juga membuat `dist\version.json`
(berisi versi, SHA-256 installer, dan alamat unduhan) untuk pembaruan otomatis.

Pengaturan yang bisa diubah dari command line:

| Perubahan | Perintah |
|---|---|
| Nomor versi | ubah `VERSION` pada `project(...)` di `CMakeLists.txt` (installer mengikutinya otomatis) |
| Lokasi exe selain `build\Release` (misalnya NMake/Ninja) | `ISCC /DBuildDir=..\build installer\cafetaria.iss` |

Perilaku installer:

- **Upgrade**: `AppId` di skrip dibuat tetap, jadi menjalankan installer versi baru
  menimpa versi lama. Jangan ganti `AppId` setelah dibagikan.
- **Data aman**: database ada di `%APPDATA%\CafetariaQueue`, di luar folder program.
  Saat uninstall, installer bertanya apakah data ikut dihapus (default: tidak).
- **WebView2**: installer mengecek WebView2 Runtime dan memberi peringatan jika belum ada.
- **Kenapa kadang diminta restart?** Penyebab paling mungkin adalah `vc_redist.x64.exe` mengganti file runtime
  yang sedang dipakai Windows, sehingga Inno Setup meminta restart. Karena itu installer hanya menjalankannya
  jika Visual C++ Runtime belum ada atau lebih lama dari `MinVCMinor` (50 untuk Visual Studio 2026; ubah di
  `cafetaria.iss` jika memakai versi lain). Untuk memastikan penyebabnya, jalankan
  `CafetariaQueue-Setup.exe /LOG=C:\temp\setup.log` dan cari kata *restart* di berkas log itu.
- **Instalasi senyap** (tanpa pertanyaan): `CafetariaQueue-Setup.exe /SILENT`.
  Inilah yang dipakai fitur pembaruan otomatis.
- Wizard berbahasa Inggris. Terjemahan Indonesia tidak bawaan Inno Setup;
  cara mengaktifkannya ada di komentar `[Languages]` pada skrip.
- Windows SmartScreen akan memperingatkan karena installer belum ditandatangani
  (code signing berbayar). Untuk tugas, klik *More info* lalu *Run anyway*.

## Git: berkas yang tidak perlu di-commit

`.gitignore` sudah mengecualikan `build/`, `dist/` (installer dan `version.json` hasil build), `installer/redist/*.exe`
(`vc_redist`), `.vs/`, `out/`, `*.db`, dan `*.log`. Installer dibagikan lewat **GitHub Releases**, bukan di repository.

Jika berkas besar terlanjur di-commit, menambahkannya ke `.gitignore` saja tidak cukup. Lepaskan dari Git:

```
git rm --cached installer/redist/vc_redist.x64.exe
git rm -r --cached dist build
git commit -m "Berhenti melacak berkas build"
```

Riwayat lama tetap menyimpan berkas itu. Jika ukuran repository masih besar, bersihkan riwayat dengan `git filter-repo`.

## Pembaruan otomatis

Aplikasi tetap berjalan penuh tanpa internet. Jika alamat `version.json` sudah dikonfigurasi,
aplikasi memeriksa versi baru 5 detik setelah dibuka dan setiap 6 jam, di thread latar belakang.
Kegagalan jaringan diabaikan tanpa pesan. Kasir juga bisa menekan **Cek pembaruan** kapan saja.

Alurnya:

```
version.json di server --> bandingkan versi --> banner "Versi X tersedia" di halaman kasir
   --> kasir klik "Perbarui sekarang" --> unduh installer --> cek SHA-256
   --> jalankan installer senyap --> aplikasi menutup diri --> installer membuka aplikasi lagi
```

Saat mengunduh, banner menampilkan persen dan bilah kemajuan (misalnya "60% (2,4 MB dari 4,0 MB)"). Aplikasi
memantau ukuran berkas sementara yang ditulis `curl`, lalu membandingkannya dengan `ukuran` di `version.json`.

Pemasangan **tidak** terjadi otomatis tanpa persetujuan, supaya layanan tidak terputus di tengah
antrean. Data aman karena database ada di folder terpisah, dan antrean dipulihkan saat aplikasi
dibuka lagi (sekitar setengah menit tanpa layanan).

### Format version.json

```json
{
  "version": "1.1.0",
  "url": "https://github.com/USER/REPO/releases/download/v1.1.0/CafetariaQueue-Setup.exe",
  "sha256": "64 karakter heksadesimal dari installer",
  "ukuran": 12345678,
  "catatan": "Ringkasan perubahan (opsional)"
}
```

`url` wajib HTTPS. `ukuran` (jumlah byte installer, opsional) dipakai untuk menampilkan **persen unduhan** dan
memeriksa ukuran akhir berkas; tanpa kolom ini aplikasi hanya menampilkan jumlah MB yang sudah terunduh.
`catatan` boleh dihilangkan. File ini dibuat otomatis oleh
`installer\build-installer.bat` di folder `dist\` (termasuk `sha256` dan `ukuran`). `url` otomatis mengikuti nomor versi
(`.../releases/download/v<versi>/CafetariaQueue-Setup.exe`); tinggal isi `catatan`.

### Pengaturan sekali di awal (contoh memakai GitHub)

1. Buat repository GitHub publik, misalnya `USER/cafetaria-update`.
2. Saat konfigurasi build, tanamkan alamat manifest ke dalam aplikasi
   (perintah di bawah untuk Command Prompt/CMD; `^` menyambung baris):
   ```
   cmake -S . -B build -G "Visual Studio 18 2026" ^
         -DUPDATE_URL=https://raw.githubusercontent.com/USER/cafetaria-update/main/version.json
   ```
3. Bagikan installer versi pertama ini secara manual. **Versi yang dibangun tanpa
   `UPDATE_URL` tidak bisa memperbarui dirinya sendiri.**

### Merilis versi baru

1. Naikkan `VERSION` di `project(...)` pada `CMakeLists.txt` (misalnya `1.1.0`).
2. Bangun ulang dan buat installer. Isi `CQ_DOWNLOAD_URL` agar `version.json` langsung benar:
   ```
   set CQ_DOWNLOAD_URL=https://github.com/USER/cafetaria-update/releases/download/v1.1.0/CafetariaQueue-Setup.exe
   installer\build-installer.bat
   ```
3. Di GitHub, buat **Release** bertag `v1.1.0` dan unggah `dist\CafetariaQueue-Setup.exe`.
4. **Terakhir**, ganti `version.json` di repository dengan `dist\version.json` (isi `catatan` dulu).
   Urutan ini penting: manifest baru diumumkan setelah installernya benar-benar tersedia.
   GitHub bisa menyimpan cache file mentah sekitar 5 menit.

### Cara mencoba tanpa internet

Taruh `version.json` dan installer di satu folder, jalankan `python -m http.server 9100`
di folder itu, lalu jalankan aplikasi dengan
`cafetaria.exe --update-url http://127.0.0.1:9100/version.json`.
Alamat `http://` hanya diterima untuk `127.0.0.1` dan `localhost`.

### Cara kerja teknis dan batasannya

- Unduhan memakai `curl.exe` bawaan Windows 10 versi 1803 ke atas (`System32\curl.exe`),
  dijalankan tanpa shell. Di Linux/macOS aplikasi hanya memeriksa dan memverifikasi unduhan;
  pemasangan otomatis khusus Windows.
- Aplikasi hanya menerima URL `https://`, menolak karakter aneh, dan membatasi ukuran
  (manifest 64 KB, installer 300 MB, waktu tunggu terbatas).
- Keutuhan installer dicek dengan **SHA-256** dari manifest. Perlindungan ini bergantung pada
  keamanan tempat `version.json` disimpan: siapa pun yang bisa mengubah manifest bisa
  mengarahkan pembaruan. Amankan akun GitHub dengan verifikasi dua langkah.
  Untuk keamanan lebih tinggi, tambahkan tanda tangan digital pada manifest atau
  *code signing* pada installer.
- Pada Windows, `curl` dipanggil dengan `--ssl-no-revoke` karena pengecekan pencabutan
  sertifikat sering gagal di jaringan kampus atau proxy.
- Installer dijalankan dengan `/SILENT /NORESTART` dan `/LOG`. Jika pembaruan gagal tanpa pesan, baca
  `%TEMP%\CafetariaQueue-update\setup.log` dan `%APPDATA%\CafetariaQueue\aplikasi.log`.
- Setelah installer berjalan, aplikasi menutup jendelanya lewat `dispatch()` (di Windows `terminate()` dari thread
  lain tidak berefek). Jika aplikasi masih hidup 15 detik kemudian, banner meminta kasir menutupnya manual.
- Thread pembaruan menangkap semua exception, jadi manifest rusak tidak akan menjatuhkan
  aplikasi kasir.

## Cara pakai

1. Jalankan `cafetaria`. Jendela kasir terbuka (alamat pelanggan ada di tombol *Alamat untuk pelanggan*).
2. **Isi menu**: klik *Kelola menu*, lalu tambahkan nama dan harga (atau *Isi dengan menu contoh*).
   Instalasi baru dimulai dengan menu kosong.
3. **Buka toko**: klik *Buka toko* di bar atas halaman kasir. Nomor antrean mulai dari 1.
4. Hubungkan komputer kasir dan HP pelanggan ke **Wi-Fi yang sama**
   (atau nyalakan hotspot).
5. Di halaman kasir, klik **Alamat untuk pelanggan**, lalu pelanggan memindai QR
   atau mengetik alamatnya (contoh `http://192.168.1.5:8080/pesan.html`).
6. Pelanggan mengisi nama, memilih menu, lalu *Kirim pesanan*. Mereka mendapat
   nomor antrean dan halaman status yang diperbarui otomatis tiap 3 detik.
7. Kasir menekan **Proses berikutnya** untuk mengambil pesanan terdepan, lalu
   **Selesai** setelah makanan diserahkan. Tombol *Selesai* hanya aktif pada pesanan yang paling awal diproses;
   pesanan lain menunggu gilirannya (tertulis "Setelah #N"), walau makanannya sudah siap lebih dulu.
8. Akhir hari: klik **Tutup toko** (hanya bisa jika semua pesanan sudah selesai). Saat toko dibuka lagi,
   nomor antrean kembali mulai dari 1.

### Jika HP tidak bisa membuka halaman

- Saat pertama dijalankan, Windows Firewall menampilkan dialog. Centang **Private networks**.
- Wi-Fi kampus sering memblokir komunikasi antar-perangkat (*client isolation*).
  Gunakan **hotspot** dari HP atau dari komputer kasir.
- Kalau QR menampilkan beberapa alamat, pilih yang satu jaringan dengan HP pelanggan.

## API

Semua respons berupa JSON. Endpoint bertanda *kasir* hanya diterima dari `127.0.0.1`
(komputer yang menjalankan aplikasi); dari perangkat lain dijawab 403.

| Method dan path | Akses | Fungsi |
|---|---|---|
| `GET /api/toko` | semua | status toko: `buka`, `sejak`, `nomor_berikutnya` |
| `GET /api/menu` | semua | daftar menu yang tampil |
| `POST /api/pesanan` | semua | buat pesanan, isi: `{"nama":"Rina","item":[{"menu_id":1,"jumlah":2}]}` |
| `GET /api/pesanan/<id>` | semua | status pesanan + `didepan` (jumlah pesanan di depannya). `id` adalah ID internal; `nomor` adalah nomor antrean yang dilihat pelanggan |
| `GET /api/antrean` | kasir | daftar `menunggu` dan `diproses` |
| `GET /api/riwayat` | kasir | 15 pesanan selesai terakhir |
| `POST /api/proses` | kasir | ambil pesanan terdepan (dequeue), status jadi `diproses` |
| `POST /api/selesai/<id>` | kasir | tandai selesai. 409 jika bukan pesanan yang paling awal diproses; 404 jika tidak sedang diproses |
| `POST /api/toko/buka` | kasir | buka toko (sesi baru, nomor mulai dari 1) |
| `POST /api/toko/tutup` | kasir | tutup toko; ditolak (409) jika masih ada pesanan belum selesai |
| `GET /api/menu/semua` | kasir | semua menu termasuk yang disembunyikan |
| `POST /api/menu` | kasir | tambah menu: `{"nama":"Nasi Uduk","harga":12000}` |
| `PUT /api/menu/<id>` | kasir | ubah menu: `{"nama":..., "harga":..., "aktif":true}` |
| `DELETE /api/menu/<id>` | kasir | hapus menu (riwayat pesanan tidak berubah) |
| `POST /api/menu/contoh` | kasir | isi menu contoh, hanya jika menu masih kosong |
| `GET /api/info` | kasir | alamat LAN untuk QR |
| `GET /api/update` | kasir | status pembaruan (`idle`, `memeriksa`, `tidak_ada`, `tersedia`, `mengunduh`, `memverifikasi`, `memasang`, `gagal_periksa`, `gagal_pasang`) beserta `persen`, `unduh_byte`, `total_byte` |
| `POST /api/update/cek` | kasir | periksa versi baru sekarang |
| `POST /api/update/pasang` | kasir | unduh dan pasang versi yang tersedia |

Harga **tidak pernah** dipercaya dari klien: server menghitung total dari tabel `menu`.

## Database

File `antrean.db` ada di folder data pengguna:

- Windows: `%APPDATA%\CafetariaQueue\`
- Linux: `~/.local/share/cafetaria-queue/`
- macOS: `~/Library/Application Support/CafetariaQueue/`

Tabel: `menu` (kosong di awal; diisi lewat halaman Kelola menu), `sesi` (satu baris per periode toko buka-tutup),
`pesanan` (`id` internal, `no_antrean` per sesi, `sesi_id`), dan `item_pesanan` (menyimpan nama dan harga saat dipesan).
Database dari versi sebelumnya dimigrasi otomatis saat aplikasi dibuka; datanya menjadi sesi 1. Versi skema dicatat di `PRAGMA user_version`;
untuk menambah kolom nanti, tambahkan blok `if (versi < 2)` di `Database::migrasi()`.

Mengelola menu cukup lewat halaman *Kelola menu*. Catatan kejadian dan galat ada di `aplikasi.log` pada folder yang sama.
Mengosongkan semua data: tutup aplikasi lalu hapus `antrean.db`.

## Ide pengembangan berikutnya

- Pembaruan otomatis yang menunggu saat antrean kosong, atau pemasangan terjadwal di luar jam layanan.
- Tanda tangan digital pada `version.json` agar pembaruan tidak bergantung penuh pada keamanan server.
- Nomor antrean yang mulai dari 1 setiap hari (tambah kolom tanggal).
- Halaman admin untuk mengelola menu dan harga.
- Cetak struk, laporan penjualan harian.
- Hilangkan jendela konsol di Windows: pakai `WinMain` dan `add_executable(... WIN32 ...)`.
- Ganti polling dengan Server-Sent Events agar status pelanggan lebih instan.

## Catatan keamanan

- Server memakai HTTP biasa tanpa login, cukup untuk jaringan lokal tugas/demo.
  Siapa pun di jaringan yang sama bisa membuat pesanan; kalau perlu, batasi
  jumlah pesanan aktif per perangkat.
- ID pesanan berurutan, jadi siapa pun di jaringan yang sama bisa menebak alamat status pesanan orang lain
  (nama dan isi pesanan). Untuk keamanan lebih baik, ganti ID dengan token acak.
- Nama pelanggan selalu ditampilkan sebagai teks (bukan HTML), jadi tidak bisa
  menyisipkan skrip ke layar kasir.
- Aplikasi sengaja menolak dibuka dua kali pada port yang sama, supaya antrean
  tidak terpecah.
- Endpoint pembaruan hanya bisa dipakai dari komputer kasir. Detail keamanan unduhan
  ada di bagian *Pembaruan otomatis*.

## Status pengujian

Diuji di Linux: seluruh API, logika antrean, migrasi database lama ke skema sesi, buka/tutup toko, pengelolaan menu,
alur lengkap di browser (pesan dari layar HP, proses di kasir), pemulihan data, alur pembaruan (termasuk manifest
rusak, checksum salah, server mati, dan URL tidak aman), dan penutupan jendela dari thread lain.
Seluruh kode juga berhasil dikompilasi untuk Windows (MinGW). Bagian yang **belum diuji di Windows
asli**: menjalankan `curl.exe`, menjalankan installer senyap, mode aplikasi GUI tanpa terminal,
kotak dialog galat, persen unduhan (dengan server lambat), penutupan aplikasi lewat `dispatch()` saat pembaruan, serta skrip Inno Setup dan file batch.

## Pustaka pihak ketiga

cpp-httplib (MIT), nlohmann/json (MIT), SQLiteCpp (MIT) dan SQLite (domain publik),
webview (MIT), qrcode-generator oleh Kazuhiko Arase (MIT, `ui/js/vendor/qrcode.js`).
