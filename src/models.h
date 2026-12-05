#pragma once
// Struktur data yang dipakai di seluruh aplikasi.
#include <string>
#include <vector>

namespace cq {

enum class Status { Menunggu, Diproses, Selesai };

inline std::string toString(Status s) {
  switch (s) {
    case Status::Menunggu: return "menunggu";
    case Status::Diproses: return "diproses";
    case Status::Selesai:  return "selesai";
  }
  return "menunggu";
}

inline Status statusFromString(const std::string& s) {
  if (s == "diproses") return Status::Diproses;
  if (s == "selesai")  return Status::Selesai;
  return Status::Menunggu;
}

struct MenuItem {
  int id = 0;
  std::string nama;
  int harga = 0;      // rupiah
  bool aktif = true;
};

struct ItemPesanan {
  std::string menu;
  int jumlah = 0;
  int harga = 0;      // harga satuan saat dipesan
};

struct Pesanan {
  int id = 0;         // ID internal (kunci database); dipakai di alamat/API
  int nomor = 0;      // nomor antrean yang dilihat pelanggan; mulai dari 1 setiap toko dibuka
  int sesiId = 0;     // sesi buka-tutup toko tempat pesanan ini dibuat
  std::string nama;
  std::vector<ItemPesanan> item;
  int total = 0;
  Status status = Status::Menunggu;
  std::string waktuMasuk;
  std::string waktuSelesai;
};

// Satu periode toko buka sampai tutup. Nomor antrean mulai dari 1 pada tiap sesi.
struct Sesi {
  int id = 0;
  std::string dibuka;
  std::string ditutup;                      // kosong = toko masih buka
  bool buka() const { return ditutup.empty(); }
};

}  // namespace cq
