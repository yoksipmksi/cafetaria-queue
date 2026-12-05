#include "layanan.h"

#include <algorithm>
#include <map>

#include "util.h"

namespace cq {

namespace {
constexpr size_t kMaksNama = 60;          // byte (nama pelanggan dan nama menu)
constexpr int kMaksJumlah = 20;           // per menu
constexpr size_t kMaksBaris = 30;         // jenis menu per pesanan
constexpr int kMaksHarga = 10'000'000;    // rupiah

std::string periksaNamaMenu(const std::string& mentah) {
  const std::string nama = trim(mentah);
  if (nama.empty()) throw KesalahanInput("Nama menu wajib diisi.");
  if (nama.size() > kMaksNama) throw KesalahanInput("Nama menu terlalu panjang (maksimal 60 karakter).");
  return nama;
}

void periksaHarga(int harga) {
  if (harga < 0 || harga > kMaksHarga)
    throw KesalahanInput("Harga harus antara Rp0 dan Rp10.000.000.");
}
}  // namespace

Layanan::Layanan(Database& db) : db_(db) {
  antrean_.pulihkan(db_.pesananAktif());
  auto sesi = db_.sesiTerakhir();
  sesiAktif_ = (sesi && sesi->buka()) ? sesi->id : 0;
}

// ====================== Toko ======================

StatusToko Layanan::statusTokoTanpaKunci() {
  StatusToko st;
  st.buka = sesiAktif_ != 0;
  st.menunggu = static_cast<int>(antrean_.menunggu().size());
  st.diproses = static_cast<int>(antrean_.diproses().size());
  if (st.buka) {
    st.sesiId = sesiAktif_;
    if (auto sesi = db_.sesiTerakhir()) st.sejak = sesi->dibuka;
    st.nomorBerikutnya = db_.nomorBerikutnya(sesiAktif_);
  }
  return st;
}

StatusToko Layanan::statusToko() {
  std::lock_guard<std::mutex> kunci(mtx_);
  return statusTokoTanpaKunci();
}

StatusToko Layanan::bukaToko() {
  std::lock_guard<std::mutex> kunci(mtx_);
  if (sesiAktif_ != 0) throw KonflikKeadaan("Toko sudah buka.");
  sesiAktif_ = db_.bukaSesi();
  return statusTokoTanpaKunci();
}

StatusToko Layanan::tutupToko() {
  std::lock_guard<std::mutex> kunci(mtx_);
  if (sesiAktif_ == 0) throw KonflikKeadaan("Toko sudah tutup.");
  const size_t sisa = antrean_.menunggu().size() + antrean_.diproses().size();
  if (sisa > 0)
    throw KonflikKeadaan("Masih ada " + std::to_string(sisa) +
                         " pesanan yang belum selesai. Selesaikan dulu sebelum menutup toko.");
  db_.tutupSesi(sesiAktif_);
  sesiAktif_ = 0;
  return statusTokoTanpaKunci();
}

// ====================== Menu ======================

std::vector<MenuItem> Layanan::menu() {
  std::lock_guard<std::mutex> kunci(mtx_);
  return db_.semuaMenu(true);
}

std::vector<MenuItem> Layanan::semuaMenu() {
  std::lock_guard<std::mutex> kunci(mtx_);
  return db_.semuaMenu(false);
}

MenuItem Layanan::tambahMenu(const std::string& namaMentah, int harga) {
  const std::string nama = periksaNamaMenu(namaMentah);
  periksaHarga(harga);
  std::lock_guard<std::mutex> kunci(mtx_);
  if (db_.namaMenuAda(nama, 0)) throw KesalahanInput("Menu dengan nama itu sudah ada.");
  const int id = db_.tambahMenu(nama, harga);
  return *db_.cariMenu(id);
}

MenuItem Layanan::ubahMenu(int id, const std::string& namaMentah, int harga, bool aktif) {
  const std::string nama = periksaNamaMenu(namaMentah);
  periksaHarga(harga);
  std::lock_guard<std::mutex> kunci(mtx_);
  if (!db_.cariMenu(id)) throw TidakDitemukan("Menu tidak ditemukan.");
  if (db_.namaMenuAda(nama, id)) throw KesalahanInput("Menu dengan nama itu sudah ada.");
  db_.ubahMenu(id, nama, harga, aktif);
  return *db_.cariMenu(id);
}

void Layanan::hapusMenu(int id) {
  std::lock_guard<std::mutex> kunci(mtx_);
  if (!db_.hapusMenu(id)) throw TidakDitemukan("Menu tidak ditemukan.");
}

int Layanan::isiMenuContoh() {
  std::lock_guard<std::mutex> kunci(mtx_);
  if (db_.jumlahMenu() > 0) throw KonflikKeadaan("Menu contoh hanya bisa diisi saat menu masih kosong.");
  return db_.isiMenuContoh();
}

// ====================== Pesanan ======================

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
  if (sesiAktif_ == 0) throw KonflikKeadaan("Toko sedang tutup. Pesanan belum bisa diterima.");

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

  const PesananBaru baru = db_.simpanPesanan(pesanan, sesiAktif_);   // simpan permanen
  auto tersimpan = db_.cariPesanan(baru.id);                         // lengkap dengan waktu_masuk
  if (tersimpan) pesanan = *tersimpan;
  else { pesanan.id = baru.id; pesanan.nomor = baru.nomor; pesanan.sesiId = sesiAktif_; }
  antrean_.masuk(pesanan);                                           // ENQUEUE di memori
  return pesanan;
}

std::optional<Pesanan> Layanan::prosesBerikutnya() {
  std::lock_guard<std::mutex> kunci(mtx_);
  auto p = antrean_.prosesBerikutnya();              // DEQUEUE di memori
  if (p) db_.ubahStatus(p->id, Status::Diproses);
  return p;
}

std::optional<Pesanan> Layanan::selesaikan(int id) {
  std::lock_guard<std::mutex> kunci(mtx_);
  const auto& sedangDiproses = antrean_.diproses();
  const bool adaDiProses = std::any_of(sedangDiproses.begin(), sedangDiproses.end(),
                                       [id](const Pesanan& x) { return x.id == id; });
  if (!adaDiProses) return std::nullopt;                      // -> 404
  if (sedangDiproses.front().id != id)                        // bukan yang pertama diproses
    throw KonflikKeadaan("Selesaikan pesanan nomor " + std::to_string(sedangDiproses.front().nomor) +
                         " lebih dulu. Pesanan diselesaikan sesuai urutan diproses.");
  auto p = antrean_.selesaikan(id);
  if (!p) return std::nullopt;
  db_.ubahStatus(id, Status::Selesai);
  auto terbaru = db_.cariPesanan(id);                // lengkap dengan waktu_selesai
  return terbaru ? terbaru : p;
}

std::optional<StatusPesanan> Layanan::status(int id) {
  std::lock_guard<std::mutex> kunci(mtx_);
  if (auto p = antrean_.cari(id)) return StatusPesanan{*p, antrean_.didepan(id)};
  if (auto p = db_.cariPesanan(id)) return StatusPesanan{*p, -1};  // sudah selesai
  return std::nullopt;
}

RingkasanAntrean Layanan::antrean() {
  std::lock_guard<std::mutex> kunci(mtx_);
  RingkasanAntrean r;
  r.menunggu.assign(antrean_.menunggu().begin(), antrean_.menunggu().end());
  r.diproses.assign(antrean_.diproses().begin(), antrean_.diproses().end());
  return r;
}

std::vector<Pesanan> Layanan::riwayat(int batas) {
  std::lock_guard<std::mutex> kunci(mtx_);
  return db_.riwayat(batas);
}

}  // namespace cq
