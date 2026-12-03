#pragma once
// Lapisan logika aplikasi: menggabungkan Antrean (memori) + Database (SQLite)
// dan menjaganya aman dipakai dari banyak thread (kasir + HP pelanggan).
#include <mutex>
#include <optional>
#include <stdexcept>
#include <vector>

#include "antrean.h"
#include "database.h"

namespace cq {

// Dilempar kalau input dari pelanggan/kasir tidak valid -> HTTP 400.
class KesalahanInput : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

struct PilihanItem {
  int menuId = 0;
  int jumlah = 0;
};

struct StatusPesanan {
  Pesanan pesanan;
  int didepan = -1;   // jumlah pesanan di depannya; -1 kalau tidak menunggu
};

struct RingkasanAntrean {
  std::vector<Pesanan> menunggu;
  std::vector<Pesanan> diproses;
};

class Layanan {
 public:
  explicit Layanan(Database& db);

  std::vector<MenuItem> menu();

  // Harga selalu diambil dari database, bukan dari klien.
  Pesanan tambahPesanan(const std::string& nama,
                        const std::vector<PilihanItem>& pilihan);

  std::optional<Pesanan> prosesBerikutnya();
  std::optional<Pesanan> selesaikan(int nomor);

  std::optional<StatusPesanan> status(int nomor);
  RingkasanAntrean antrean();
  std::vector<Pesanan> riwayat(int batas);

 private:
  std::mutex mtx_;
  Database& db_;
  Antrean antrean_;
};

}  // namespace cq
