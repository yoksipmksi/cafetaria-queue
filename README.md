# Sistem Antrean Pemesanan Makanan Cafet Kampus

Aplikasi desktop offline untuk mengelola antrean pesanan kafetaria dengan
**struktur data Queue (FIFO)**. Logika ditulis dengan **C++**, tampilan dengan
**HTML/CSS/JS** yang dibuka di jendela **webview**, dan data disimpan di **SQLite**.

Pelanggan bisa memesan lewat HP selama satu jaringan Wi-Fi dengan komputer kasir
(tanpa internet). Kasir memproses pesanan sesuai urutan masuk.

## Fitur

- Pesanan masuk mendapat **nomor antrean otomatis**.
- Kasir melihat tiga daftar: **menunggu**, **sedang diproses**, dan **selesai terakhir**.
- Pesanan diproses berdasarkan urutan masuk (**FIFO**), dengan tombol *Proses berikutnya*.
- Pelanggan memesan dari HP dan memantau status pesanannya sendiri
  (menunggu, sedang disiapkan, selesai, plus jumlah pesanan di depannya).
- Kasir juga bisa menambah pesanan langsung (pelanggan yang datang ke konter).
- Data tersimpan di SQLite, jadi **antrean tidak hilang** saat aplikasi ditutup.
- Kode QR alamat pelanggan (dibuat offline) di halaman kasir.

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
│   └── util.h/.cc     # lokasi folder, alamat IP, fungsi bantu
├── installer/
│   ├── cafetaria.iss          # skrip Inno Setup
│   ├── build-installer.bat    # build Release + buat installer sekaligus
│   └── redist/                # (opsional) taruh vc_redist.x64.exe di sini
└── ui/
    ├── kasir.html     # halaman kasir (dibuka di jendela webview)
    ├── pesan.html     # halaman pesan (pelanggan dan kasir)
    ├── status.html    # halaman status pesanan (pelanggan)
    ├── css/style.css
    └── js/
        ├── common.js  # fungsi bantu: api(), h(), rupiah()
        ├── kasir.js, pesan.js, status.js
        └── vendor/qrcode.js   # library QR (MIT), disimpan lokal agar offline
```

## Konsep Queue di kode

| Konsep di dokumen tugas | Lokasi di kode |
|---|---|
| Tambah pesanan (enqueue) | `Antrean::masuk()` memakai `push_back` pada `std::deque` |
| Proses pesanan (dequeue) | `Antrean::prosesBerikutnya()` memakai `front` dan `pop_front` |
| Tampilkan antrean | `GET /api/antrean`, ditampilkan `kasir.js` |
| Pesanan selesai dihapus dari antrean | `Antrean::selesaikan()` |
| Nomor antrean otomatis | `AUTOINCREMENT` di tabel `pesanan` |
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
| `--no-window` | jalankan server saja, buka lewat browser |
| `--debug` | aktifkan DevTools di jendela (klik kanan, Inspect) |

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
   cmake -S . -B build -G "Visual Studio 18 2026"
   cmake --build build --config Release
   ```
3. (Opsional, disarankan) Unduh `vc_redist.x64.exe` dari https://aka.ms/vc14/vc_redist.x64.exe
   dan taruh di `installer\redist\`. Installer akan ikut membawanya supaya program jalan
   di komputer yang belum punya Visual C++ Runtime. Tanpa file ini, installer tetap jadi.
4. Jalankan `installer\build-installer.bat`, atau buka `installer\cafetaria.iss` di Inno Setup
   lalu tekan Compile (Ctrl+F9).

Hasilnya ada di `dist\CafetariaQueue-Setup.exe`.

Pengaturan yang bisa diubah dari command line:

| Perubahan | Perintah |
|---|---|
| Nomor versi | `ISCC /DAppVersion=1.0.1 installer\cafetaria.iss` |
| Lokasi exe selain `build\Release` (misalnya NMake/Ninja) | `ISCC /DBuildDir=..\build installer\cafetaria.iss` |

Perilaku installer:

- **Upgrade**: `AppId` di skrip dibuat tetap, jadi menjalankan installer versi baru
  menimpa versi lama. Jangan ganti `AppId` setelah dibagikan.
- **Data aman**: database ada di `%APPDATA%\CafetariaQueue`, di luar folder program.
  Saat uninstall, installer bertanya apakah data ikut dihapus (default: tidak).
- **WebView2**: installer mengecek WebView2 Runtime dan memberi peringatan jika belum ada.
- **Instalasi senyap** (tanpa pertanyaan): `CafetariaQueue-Setup.exe /SILENT`.
  Ini berguna nanti untuk fitur auto-update.
- Wizard berbahasa Inggris. Terjemahan Indonesia tidak bawaan Inno Setup;
  cara mengaktifkannya ada di komentar `[Languages]` pada skrip.
- Windows SmartScreen akan memperingatkan karena installer belum ditandatangani
  (code signing berbayar). Untuk tugas, klik *More info* lalu *Run anyway*.

## Cara pakai

1. Jalankan `cafetaria`. Jendela kasir terbuka dan konsol mencetak alamat untuk pelanggan.
2. Hubungkan komputer kasir dan HP pelanggan ke **Wi-Fi yang sama**
   (atau nyalakan hotspot).
3. Di halaman kasir, klik **Alamat untuk pelanggan**, lalu pelanggan memindai QR
   atau mengetik alamatnya (contoh `http://192.168.1.5:8080/pesan.html`).
4. Pelanggan mengisi nama, memilih menu, lalu *Kirim pesanan*. Mereka mendapat
   nomor antrean dan halaman status yang diperbarui otomatis tiap 3 detik.
5. Kasir menekan **Proses berikutnya** untuk mengambil pesanan terdepan, lalu
   **Selesai** setelah makanan diserahkan.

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
| `GET /api/menu` | semua | daftar menu aktif |
| `POST /api/pesanan` | semua | buat pesanan, isi: `{"nama":"Rina","item":[{"menu_id":1,"jumlah":2}]}` |
| `GET /api/pesanan/<nomor>` | semua | status pesanan + `didepan` (jumlah pesanan di depannya) |
| `GET /api/antrean` | kasir | daftar `menunggu` dan `diproses` |
| `GET /api/riwayat` | kasir | 15 pesanan selesai terakhir |
| `POST /api/proses` | kasir | ambil pesanan terdepan (dequeue), status jadi `diproses` |
| `POST /api/selesai/<nomor>` | kasir | tandai selesai |
| `GET /api/info` | kasir | alamat LAN untuk QR |

Harga **tidak pernah** dipercaya dari klien: server menghitung total dari tabel `menu`.

## Database

File `antrean.db` ada di folder data pengguna:

- Windows: `%APPDATA%\CafetariaQueue\`
- Linux: `~/.local/share/cafetaria-queue/`
- macOS: `~/Library/Application Support/CafetariaQueue/`

Tabel: `menu` (diisi 8 menu contoh saat pertama dibuka), `pesanan`, `item_pesanan`
(menyimpan harga satuan saat dipesan). Versi skema dicatat di `PRAGMA user_version`;
untuk menambah kolom nanti, tambahkan blok `if (versi < 2)` di `Database::migrasi()`.

Mengganti menu: ubah tabel `menu` dengan aplikasi SQLite apa pun (misalnya DB Browser
for SQLite) saat aplikasi ditutup. Mengosongkan semua data: tutup aplikasi lalu hapus `antrean.db`.

## Ide pengembangan berikutnya

- **Auto-update**: taruh `version.json` (versi, URL zip, SHA-256) di GitHub Releases atau
  server sendiri. Saat start, cek di thread terpisah dan abaikan jika offline. Update `ui/`
  cukup mengganti folder; update exe butuh `updater.exe` kecil. Data ada di folder
  terpisah, jadi aman dari update.
- Nomor antrean yang mulai dari 1 setiap hari (tambah kolom tanggal).
- Halaman admin untuk mengelola menu dan harga.
- Cetak struk, laporan penjualan harian.
- Hilangkan jendela konsol di Windows: pakai `WinMain` dan `add_executable(... WIN32 ...)`.
- Ganti polling dengan Server-Sent Events agar status pelanggan lebih instan.

## Catatan keamanan

- Server memakai HTTP biasa tanpa login, cukup untuk jaringan lokal tugas/demo.
  Siapa pun di jaringan yang sama bisa membuat pesanan; kalau perlu, batasi
  jumlah pesanan aktif per perangkat.
- Nama pelanggan selalu ditampilkan sebagai teks (bukan HTML), jadi tidak bisa
  menyisipkan skrip ke layar kasir.
- Aplikasi sengaja menolak dibuka dua kali pada port yang sama, supaya antrean
  tidak terpecah.

## Pustaka pihak ketiga

cpp-httplib (MIT), nlohmann/json (MIT), SQLiteCpp (MIT) dan SQLite (domain publik),
webview (MIT), qrcode-generator oleh Kazuhiko Arase (MIT, `ui/js/vendor/qrcode.js`).
