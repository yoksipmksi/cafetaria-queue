#pragma once
// Inti konsep tugas: struktur data Queue dengan prinsip FIFO.
// Kelas ini murni logika di memori (tanpa database, tanpa thread).
#include <deque>
#include <optional>
#include <vector>

#include "models.h"

namespace cq {

class Antrean {
 public:
  // ENQUEUE: pesanan baru masuk di belakang antrean.
  void masuk(Pesanan p);

  // DEQUEUE: ambil pesanan paling depan, ubah statusnya jadi "diproses".
  std::optional<Pesanan> prosesBerikutnya();

  // Pesanan yang sedang diproses selesai -> keluar dari daftar.
  std::optional<Pesanan> selesaikan(int id);

  // Cari pesanan yang masih aktif (menunggu / diproses).
  std::optional<Pesanan> cari(int id) const;

  // Jumlah pesanan di depan pesanan ber-ID ini. -1 jika tidak sedang menunggu.
  int didepan(int id) const;

  const std::deque<Pesanan>& menunggu() const { return menunggu_; }
  const std::vector<Pesanan>& diproses() const { return diproses_; }

  // Dipakai saat aplikasi dibuka: isi ulang dari database (urut ID = urutan masuk).
  void pulihkan(const std::vector<Pesanan>& aktif);

 private:
  std::deque<Pesanan> menunggu_;    // FIFO: depan = giliran berikutnya
  std::vector<Pesanan> diproses_;   // sedang dikerjakan petugas
};

}  // namespace cq
