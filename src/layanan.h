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

// Input tidak valid -> HTTP 400.
class KesalahanInput : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// Keadaan sekarang tidak mengizinkan aksi ini (mis. toko tutup) -> HTTP 409.
class KonflikKeadaan : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// Data yang dicari tidak ada -> HTTP 404.
class TidakDitemukan : public std::runtime_error {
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

struct StatusToko {
  bool buka = false;
  int sesiId = 0;
  std::string sejak;            // waktu toko dibuka (jika buka)
  int nomorBerikutnya = 1;      // nomor antrean yang akan diberikan
  int menunggu = 0;
  int diproses = 0;
};

class Layanan {
 public:
  explicit Layanan(Database& db);

  // ---- Toko buka/tutup ----
  StatusToko statusToko();
  StatusToko bukaToko();     // sesi baru: nomor antrean mulai dari 1
  StatusToko tutupToko();    // hanya jika tidak ada pesanan yang belum selesai

  // ---- Menu ----
  std::vector<MenuItem> menu();          // hanya yang aktif (untuk pelanggan)
  std::vector<MenuItem> semuaMenu();     // termasuk yang disembunyikan (untuk kasir)
  MenuItem tambahMenu(const std::string& nama, int harga);
  MenuItem ubahMenu(int id, const std::string& nama, int harga, bool aktif);
  void hapusMenu(int id);
  int isiMenuContoh();                   // hanya jika menu masih kosong

  // ---- Pesanan ----
  // Harga selalu diambil dari database, bukan dari klien.
  Pesanan tambahPesanan(const std::string& nama, const std::vector<PilihanItem>& pilihan);
  std::optional<Pesanan> prosesBerikutnya();
  std::optional<Pesanan> selesaikan(int id);

  std::optional<StatusPesanan> status(int id);
  RingkasanAntrean antrean();
  std::vector<Pesanan> riwayat(int batas);

 private:
  StatusToko statusTokoTanpaKunci();

  std::mutex mtx_;
  Database& db_;
  Antrean antrean_;
  int sesiAktif_ = 0;    // 0 = toko tutup
};

}  // namespace cq
