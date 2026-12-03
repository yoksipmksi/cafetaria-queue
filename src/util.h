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

}  // namespace cq
