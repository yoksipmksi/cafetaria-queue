#pragma once
// Penyimpanan permanen (SQLite). Antrean di memori tetap jadi sumber logika;
// database hanya memastikan data tidak hilang saat aplikasi ditutup.
#include <SQLiteCpp/SQLiteCpp.h>

#include <filesystem>
#include <optional>
#include <vector>

#include "models.h"

namespace cq {

class Database {
 public:
  explicit Database(const std::filesystem::path& file);

  std::vector<MenuItem> semuaMenu(bool hanyaAktif = true);
  std::optional<MenuItem> cariMenu(int id);

  // Simpan pesanan baru + itemnya (satu transaksi). Mengembalikan nomor antrean.
  int simpanPesanan(const Pesanan& p);
  void ubahStatus(int nomor, Status s);

  std::optional<Pesanan> cariPesanan(int nomor);
  std::vector<Pesanan> pesananAktif();           // menunggu + diproses, urut nomor
  std::vector<Pesanan> riwayat(int batas);       // selesai, terbaru dulu

 private:
  void migrasi();
  void isiMenuContoh();
  Pesanan bacaBaris(SQLite::Statement& q);
  std::vector<ItemPesanan> muatItem(int nomor);

  SQLite::Database db_;
};

}  // namespace cq
