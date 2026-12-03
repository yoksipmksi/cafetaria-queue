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

std::optional<Pesanan> Antrean::selesaikan(int nomor) {
  auto it = std::find_if(diproses_.begin(), diproses_.end(),
                         [nomor](const Pesanan& p) { return p.nomor == nomor; });
  if (it == diproses_.end()) return std::nullopt;
  Pesanan p = *it;
  diproses_.erase(it);
  p.status = Status::Selesai;
  return p;
}

std::optional<Pesanan> Antrean::cari(int nomor) const {
  for (const auto& p : menunggu_)
    if (p.nomor == nomor) return p;
  for (const auto& p : diproses_)
    if (p.nomor == nomor) return p;
  return std::nullopt;
}

int Antrean::didepan(int nomor) const {
  int i = 0;
  for (const auto& p : menunggu_) {
    if (p.nomor == nomor) return i;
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
