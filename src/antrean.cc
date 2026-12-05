#include "antrean.h"

#include <algorithm>

namespace cq {

void Antrean::masuk(Pesanan p) {
  p.status = Status::Menunggu;
  menunggu_.push_back(std::move(p));          // enqueue
}

std::optional<Pesanan> Antrean::prosesBerikutnya() {
  if (menunggu_.empty()) return std::nullopt;
  Pesanan p = std::move(menunggu_.front());   // front
  menunggu_.pop_front();                      // dequeue
  p.status = Status::Diproses;
  diproses_.push_back(p);
  return p;
}

std::optional<Pesanan> Antrean::selesaikan(int id) {
  // Hanya yang paling depan di daftar diproses (yang pertama diproses) yang boleh selesai.
  if (diproses_.empty() || diproses_.front().id != id) return std::nullopt;
  Pesanan p = std::move(diproses_.front());
  diproses_.pop_front();
  p.status = Status::Selesai;
  return p;
}

std::optional<Pesanan> Antrean::cari(int id) const {
  for (const auto& p : menunggu_)
    if (p.id == id) return p;
  for (const auto& p : diproses_)
    if (p.id == id) return p;
  return std::nullopt;
}

int Antrean::didepan(int id) const {
  int i = 0;
  for (const auto& p : menunggu_) {
    if (p.id == id) return i;
    ++i;
  }
  return -1;
}

void Antrean::pulihkan(const std::vector<Pesanan>& aktif) {
  menunggu_.clear();
  diproses_.clear();
  for (const auto& p : aktif) {
    if (p.status == Status::Diproses) diproses_.push_back(p);
    else if (p.status == Status::Menunggu) menunggu_.push_back(p);
  }
}

}  // namespace cq
