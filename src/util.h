#pragma once
// Fungsi bantu lintas platform: lokasi folder, alamat IP, teks.
#include <filesystem>
#include <string>
#include <vector>

namespace cq {

namespace fs = std::filesystem;

// Folder tempat file .exe berada.
fs::path folderExe();

// Folder data pengguna (database). Windows: %APPDATA%\CafetariaQueue
fs::path folderData();

// Cari folder ui/ (override > di samping exe > folder kerja > folder induk).
fs::path cariFolderUi(const fs::path& override_);

// Alamat IPv4 komputer di jaringan lokal (tanpa 127.x dan 169.254.x).
std::vector<std::string> alamatLokal();

// Buang spasi di awal/akhir.
std::string trim(const std::string& s);

// Catatan (log) ke aplikasi.log di folder data. Aman dipakai dari banyak thread.
// Berguna karena aplikasi Windows tidak punya jendela konsol. Berkas > 1 MB dirotasi.
void aturFileLog(const fs::path& berkas);
void catat(const std::string& baris);

// Tampilkan galat fatal: kotak pesan di Windows (tanpa konsol), plus ke stderr dan log.
void tampilkanGalat(const std::string& pesan);

// Windows: aplikasi berjenis GUI tidak punya konsol. Jika dijalankan dari terminal tanpa
// pengalihan output, sambungkan ke konsol induk agar --help/--version tampil. (No-op di OS lain.)
void sambungkanKonsolInduk();

}  // namespace cq
