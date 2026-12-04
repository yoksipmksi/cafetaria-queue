#pragma once
// SHA-256 tanpa dependensi, untuk memeriksa keutuhan installer hasil unduhan.
#include <filesystem>
#include <string>

namespace cq {

// Hasil heksadesimal huruf kecil (64 karakter). Kosong jika berkas tidak bisa dibaca.
std::string sha256Berkas(const std::filesystem::path& berkas);

// SHA-256 dari teks (dipakai untuk pengujian).
std::string sha256Teks(const std::string& teks);

}  // namespace cq
