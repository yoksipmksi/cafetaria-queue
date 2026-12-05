#pragma once
// Penyimpanan permanen (SQLite). Antrean di memori tetap jadi sumber logika;
// database hanya memastikan data tidak hilang saat aplikasi ditutup.
#include <SQLiteCpp/SQLiteCpp.h>

#include <filesystem>
#include <optional>
#include <vector>

#include "models.h"

namespace cq {

struct PesananBaru {
  int id = 0;       // ID internal
  int nomor = 0;    // nomor antrean di sesi toko saat ini
};

class Database {
 public:
  explicit Database(const std::filesystem::path& file);

  // ---- Menu (diisi manual oleh kasir) ----
  std::vector<MenuItem> semuaMenu(bool hanyaAktif = true);
  std::optional<MenuItem> cariMenu(int id);
  int jumlahMenu();
  bool namaMenuAda(const std::string& nama, int kecualiId);   // tanpa membedakan huruf besar/kecil
  int tambahMenu(const std::string& nama, int harga);
  bool ubahMenu(int id, const std::string& nama, int harga, bool aktif);
  bool hapusMenu(int id);
  int isiMenuContoh();                                        // mengembalikan jumlah menu yang ditambahkan

  // ---- Sesi toko (buka/tutup) ----
  std::optional<Sesi> sesiTerakhir();
  int bukaSesi();
  void tutupSesi(int id);
  int nomorBerikutnya(int sesiId);

  // ---- Pesanan ----
  // Simpan pesanan + itemnya (satu transaksi) dan beri nomor antrean berikutnya di sesi itu.
  PesananBaru simpanPesanan(const Pesanan& p, int sesiId);
  void ubahStatus(int id, Status s);

  std::optional<Pesanan> cariPesanan(int id);
  std::vector<Pesanan> pesananAktif();           // menunggu + diproses, urut masuk
  std::vector<Pesanan> riwayat(int batas);       // selesai pada sesi terakhir, terbaru dulu

 private:
  void migrasi();
  Pesanan bacaBaris(SQLite::Statement& q);
  std::vector<ItemPesanan> muatItem(int pesananId);

  SQLite::Database db_;
};

}  // namespace cq
