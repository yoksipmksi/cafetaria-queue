#include "layanan.h"

#include <map>

#include "util.h"

namespace cq {

namespace {
constexpr size_t kMaksNama = 60;       // byte
constexpr int kMaksJumlah = 20;        // per menu
constexpr size_t kMaksBaris = 30;      // jenis menu per pesanan
}  // namespace

Layanan::Layanan(Database& db) : db_(db) {
  antrean_.pulihkan(db_.pesananAktif());
}

std::vector<MenuItem> Layanan::menu() {
  std::lock_guard<std::mutex> kunci(mtx_);
  return db_.semuaMenu();
}

Pesanan Layanan::tambahPesanan(const std::string& namaMentah,
                               const std::vector<PilihanItem>& pilihan) {
  const std::string nama = trim(namaMentah);
  if (nama.empty()) throw KesalahanInput("Nama pelanggan wajib diisi.");
  if (nama.size() > kMaksNama) throw KesalahanInput("Nama terlalu panjang.");
  if (pilihan.empty()) throw KesalahanInput("Pilih minimal satu menu.");

  // Gabungkan menu yang sama jika terkirim dua kali.
  std::map<int, int> gabung;
  for (const auto& p : pilihan) {
    if (p.jumlah < 1 || p.jumlah > kMaksJumlah)
      throw KesalahanInput("Jumlah per menu harus 1 sampai " + std::to_string(kMaksJumlah) + ".");
    gabung[p.menuId] += p.jumlah;
  }
  if (gabung.size() > kMaksBaris) throw KesalahanInput("Terlalu banyak jenis menu.");

  std::lock_guard<std::mutex> kunci(mtx_);

  Pesanan pesanan;
  pesanan.nama = nama;
  pesanan.status = Status::Menunggu;
  for (const auto& [id, jumlah] : gabung) {
    auto m = db_.cariMenu(id);
    if (!m || !m->aktif) throw KesalahanInput("Menu tidak tersedia.");
    if (jumlah > kMaksJumlah) throw KesalahanInput("Jumlah terlalu banyak.");
    pesanan.item.push_back({m->nama, jumlah, m->harga});
    pesanan.total += jumlah * m->harga;
  }

  pesanan.nomor = db_.simpanPesanan(pesanan);        // simpan permanen
  auto tersimpan = db_.cariPesanan(pesanan.nomor);   // ambil waktu_masuk dari DB
  if (tersimpan) pesanan = *tersimpan;
  antrean_.masuk(pesanan);                           // ENQUEUE di memori
  return pesanan;
}

std::optional<Pesanan> Layanan::prosesBerikutnya() {
  std::lock_guard<std::mutex> kunci(mtx_);
  auto p = antrean_.prosesBerikutnya();              // DEQUEUE di memori
  if (p) db_.ubahStatus(p->nomor, Status::Diproses);
  return p;
}

std::optional<Pesanan> Layanan::selesaikan(int nomor) {
  std::lock_guard<std::mutex> kunci(mtx_);
  auto p = antrean_.selesaikan(nomor);
  if (!p) return std::nullopt;
  db_.ubahStatus(nomor, Status::Selesai);
  auto terbaru = db_.cariPesanan(nomor);             // lengkap dengan waktu_selesai
  return terbaru ? terbaru : p;
}

std::optional<StatusPesanan> Layanan::status(int nomor) {
  std::lock_guard<std::mutex> kunci(mtx_);
  if (auto p = antrean_.cari(nomor)) return StatusPesanan{*p, antrean_.didepan(nomor)};
  if (auto p = db_.cariPesanan(nomor)) return StatusPesanan{*p, -1};  // sudah selesai
  return std::nullopt;
}

RingkasanAntrean Layanan::antrean() {
  std::lock_guard<std::mutex> kunci(mtx_);
  RingkasanAntrean r;
  r.menunggu.assign(antrean_.menunggu().begin(), antrean_.menunggu().end());
  r.diproses = antrean_.diproses();
  return r;
}

std::vector<Pesanan> Layanan::riwayat(int batas) {
  std::lock_guard<std::mutex> kunci(mtx_);
  return db_.riwayat(batas);
}

}  // namespace cq
