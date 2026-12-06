#include "server.h"

#include <httplib.h>

#include <nlohmann/json.hpp>
#include <thread>

#include "util.h"

namespace cq {

using json = nlohmann::json;

namespace {

json keJson(const Pesanan& p) {
  json item = json::array();
  for (const auto& i : p.item)
    item.push_back({{"menu", i.menu}, {"jumlah", i.jumlah}, {"harga", i.harga}});
  return {{"id", p.id},            // dipakai di alamat/API
          {"nomor", p.nomor},      // nomor antrean yang dilihat pelanggan
          {"nama", p.nama},
          {"item", item},
          {"total", p.total},
          {"status", toString(p.status)},
          {"waktu_masuk", p.waktuMasuk},
          {"waktu_selesai", p.waktuSelesai}};
}

json keJson(const std::vector<Pesanan>& daftar) {
  json arr = json::array();
  for (const auto& p : daftar) arr.push_back(keJson(p));
  return arr;
}

json keJson(const MenuItem& m) {
  return {{"id", m.id}, {"nama", m.nama}, {"harga", m.harga}, {"aktif", m.aktif}};
}

json keJson(const StatusToko& t) {
  return {{"buka", t.buka},
          {"sejak", t.sejak},
          {"nomor_berikutnya", t.nomorBerikutnya},
          {"menunggu", t.menunggu},
          {"diproses", t.diproses}};
}

json keJson(const StatusUpdate& u) {
  return {{"aktif", u.aktif},
          {"versi_sekarang", u.versiSekarang},
          {"status", u.status},
          {"versi_baru", u.versiBaru},
          {"catatan", u.catatan},
          {"pesan", u.pesan},
          {"bisa_pasang", u.bisaPasang},
          {"unduh_byte", u.unduhByte},
          {"total_byte", u.totalByte},
          {"persen", u.persen}};
}

void kirim(httplib::Response& res, int kode, const json& isi) {
  res.status = kode;
  res.set_header("Cache-Control", "no-store");
  res.set_content(isi.dump(), "application/json; charset=utf-8");
}

void kirimError(httplib::Response& res, int kode, const std::string& pesan) {
  kirim(res, kode, {{"error", pesan}});
}

// Menjalankan aksi dan menerjemahkan exception layanan menjadi kode HTTP.
template <typename F>
void jalankan(httplib::Response& res, F&& aksi) {
  try {
    aksi();
  } catch (const KesalahanInput& e) {
    kirimError(res, 400, e.what());
  } catch (const TidakDitemukan& e) {
    kirimError(res, 404, e.what());
  } catch (const KonflikKeadaan& e) {
    kirimError(res, 409, e.what());
  }
}

// Hanya komputer kasir (yang menjalankan aplikasi) yang dianggap "lokal".
bool dariKasir(const httplib::Request& req) {
  return req.remote_addr == "127.0.0.1" || req.remote_addr == "::1";
}

bool wajibKasir(const httplib::Request& req, httplib::Response& res) {
  if (dariKasir(req)) return true;
  kirimError(res, 403, "Hanya bisa dilakukan dari komputer kasir.");
  return false;
}

std::optional<int> bacaId(const std::string& s) {
  if (s.empty() || s.size() > 9) return std::nullopt;
  return std::stoi(s);   // sudah dijamin hanya digit oleh pola rute
}

// Membaca isi menu dari JSON: {"nama": teks, "harga": bilangan bulat, "aktif": true/false}
bool bacaMenu(const std::string& isi, std::string& nama, int& harga, bool& aktif, bool wajibAktif) {
  json b = json::parse(isi, nullptr, false);
  if (b.is_discarded() || !b.is_object()) return false;
  if (!b.contains("nama") || !b["nama"].is_string()) return false;
  if (!b.contains("harga") || !b["harga"].is_number_integer()) return false;
  const long long h = b["harga"].get<long long>();
  if (h < -2'000'000'000LL || h > 2'000'000'000LL) return false;   // rentang harga diperiksa lagi oleh layanan
  nama = b["nama"].get<std::string>();
  harga = static_cast<int>(h);
  aktif = true;
  if (b.contains("aktif")) {
    if (!b["aktif"].is_boolean()) return false;
    aktif = b["aktif"].get<bool>();
  } else if (wajibAktif) {
    return false;
  }
  return true;
}

}  // namespace

struct Server::Impl {
  Impl(Layanan& l, Updater& u, std::filesystem::path ui, int p)
      : layanan(l), updater(u), folderUi(std::move(ui)), port(p) {}

  void daftarkanRute();

  Layanan& layanan;
  Updater& updater;
  std::filesystem::path folderUi;
  int port;
  httplib::Server svr;
  std::thread thr;
};

void Server::Impl::daftarkanRute() {
  svr.set_payload_max_length(64 * 1024);
  svr.set_default_headers({{"X-Content-Type-Options", "nosniff"}});

  svr.set_exception_handler(
      [](const httplib::Request&, httplib::Response& res, std::exception_ptr ep) {
        std::string pesan = "Terjadi kesalahan di server.";
        try { if (ep) std::rethrow_exception(ep); }
        catch (const std::exception& e) { pesan += std::string(" (") + e.what() + ")"; }
        catch (...) {}
        catat("Kesalahan server: " + pesan);
        kirimError(res, 500, pesan);
      });

  // Beranda: kasir ke kasir.html, HP pelanggan ke pesan.html
  svr.Get("/", [](const httplib::Request& req, httplib::Response& res) {
    res.set_redirect(dariKasir(req) ? "/kasir.html" : "/pesan.html");
  });

  // ---- Untuk semua ----
  svr.Get("/api/toko", [this](const httplib::Request&, httplib::Response& res) {
    kirim(res, 200, keJson(layanan.statusToko()));
  });

  svr.Get("/api/menu", [this](const httplib::Request&, httplib::Response& res) {
    json arr = json::array();
    for (const auto& m : layanan.menu())
      arr.push_back({{"id", m.id}, {"nama", m.nama}, {"harga", m.harga}});
    kirim(res, 200, arr);
  });

  svr.Post("/api/pesanan", [this](const httplib::Request& req, httplib::Response& res) {
    json body = json::parse(req.body, nullptr, false);
    if (body.is_discarded() || !body.is_object() || !body.contains("nama") ||
        !body["nama"].is_string() || !body.contains("item") || !body["item"].is_array())
      return kirimError(res, 400, "Format pesanan tidak valid.");

    std::vector<PilihanItem> pilihan;
    for (const auto& it : body["item"]) {
      if (!it.is_object() || !it.value("menu_id", json()).is_number_integer() ||
          !it.value("jumlah", json()).is_number_integer())
        return kirimError(res, 400, "Format item tidak valid.");
      pilihan.push_back({it["menu_id"].get<int>(), it["jumlah"].get<int>()});
    }

    jalankan(res, [&] {
      Pesanan p = layanan.tambahPesanan(body["nama"].get<std::string>(), pilihan);
      kirim(res, 201, keJson(p));
    });
  });

  svr.Get(R"(/api/pesanan/(\d+))", [this](const httplib::Request& req, httplib::Response& res) {
    auto id = bacaId(req.matches[1]);
    auto st = id ? layanan.status(*id) : std::nullopt;
    if (!st) return kirimError(res, 404, "Pesanan tidak ditemukan.");
    json j = keJson(st->pesanan);
    j["didepan"] = st->didepan;
    kirim(res, 200, j);
  });

  // ---- Khusus kasir (127.0.0.1): toko ----
  svr.Post("/api/toko/buka", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    jalankan(res, [&] {
      auto t = layanan.bukaToko();
      catat("Toko dibuka (sesi " + std::to_string(t.sesiId) + ")");
      kirim(res, 200, keJson(t));
    });
  });

  svr.Post("/api/toko/tutup", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    jalankan(res, [&] {
      auto t = layanan.tutupToko();
      catat("Toko ditutup");
      kirim(res, 200, keJson(t));
    });
  });

  // ---- Khusus kasir: antrean ----
  svr.Get("/api/antrean", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    auto r = layanan.antrean();
    kirim(res, 200, {{"menunggu", keJson(r.menunggu)}, {"diproses", keJson(r.diproses)}});
  });

  svr.Get("/api/riwayat", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    kirim(res, 200, keJson(layanan.riwayat(15)));
  });

  svr.Post("/api/proses", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    auto p = layanan.prosesBerikutnya();
    if (!p) return kirimError(res, 409, "Tidak ada pesanan yang menunggu.");
    kirim(res, 200, keJson(*p));
  });

  svr.Post(R"(/api/selesai/(\d+))", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    auto id = bacaId(req.matches[1]);
    jalankan(res, [&] {
      auto p = id ? layanan.selesaikan(*id) : std::nullopt;
      if (!p) return kirimError(res, 404, "Pesanan itu tidak sedang diproses.");
      kirim(res, 200, keJson(*p));
    });
  });

  // ---- Khusus kasir: kelola menu ----
  svr.Get("/api/menu/semua", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    json arr = json::array();
    for (const auto& m : layanan.semuaMenu()) arr.push_back(keJson(m));
    kirim(res, 200, arr);
  });

  svr.Post("/api/menu", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    std::string nama; int harga = 0; bool aktif = true;
    if (!bacaMenu(req.body, nama, harga, aktif, false))
      return kirimError(res, 400, "Format menu tidak valid.");
    jalankan(res, [&] { kirim(res, 201, keJson(layanan.tambahMenu(nama, harga))); });
  });

  svr.Post("/api/menu/contoh", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    jalankan(res, [&] { kirim(res, 201, {{"ditambahkan", layanan.isiMenuContoh()}}); });
  });

  svr.Put(R"(/api/menu/(\d+))", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    auto id = bacaId(req.matches[1]);
    std::string nama; int harga = 0; bool aktif = true;
    if (!id || !bacaMenu(req.body, nama, harga, aktif, true))
      return kirimError(res, 400, "Format menu tidak valid.");
    jalankan(res, [&] { kirim(res, 200, keJson(layanan.ubahMenu(*id, nama, harga, aktif))); });
  });

  svr.Delete(R"(/api/menu/(\d+))", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    auto id = bacaId(req.matches[1]);
    if (!id) return kirimError(res, 404, "Menu tidak ditemukan.");
    jalankan(res, [&] { layanan.hapusMenu(*id); kirim(res, 200, {{"dihapus", *id}}); });
  });

  // ---- Khusus kasir: pembaruan aplikasi ----
  svr.Get("/api/update", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    kirim(res, 200, keJson(updater.status()));
  });

  svr.Post("/api/update/cek", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    updater.periksaSekarang();
    kirim(res, 200, keJson(updater.status()));
  });

  svr.Post("/api/update/pasang", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    std::string galat;
    if (!updater.pasang(galat)) return kirimError(res, 409, galat);
    kirim(res, 202, keJson(updater.status()));
  });

  // Alamat yang bisa dibuka pelanggan dari HP (untuk teks/QR di halaman kasir)
  svr.Get("/api/info", [this](const httplib::Request& req, httplib::Response& res) {
    if (!wajibKasir(req, res)) return;
    json alamat = json::array();
    for (const auto& ip : alamatLokal())
      alamat.push_back("http://" + ip + ":" + std::to_string(port) + "/pesan.html");
    kirim(res, 200, {{"port", port}, {"alamat", alamat}});
  });
}

Server::Server(Layanan& layanan, Updater& updater, std::filesystem::path folderUi, int port)
    : p_(std::make_unique<Impl>(layanan, updater, std::move(folderUi), port)) {}

Server::~Server() { berhenti(); }

bool Server::mulai() {
  p_->daftarkanRute();

  // Cegah dua instance aplikasi memakai port yang sama (antrean akan terpecah).
  // Bawaan cpp-httplib mengaktifkan SO_REUSEPORT di Linux, jadi kita timpa.
  p_->svr.set_socket_options([](socket_t sock) {
    int ya = 1;
#ifdef _WIN32
    setsockopt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&ya), sizeof(ya));
#else
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &ya, sizeof(ya));
#endif
  });

  if (!p_->svr.set_mount_point("/", p_->folderUi.u8string())) return false;
  // 0.0.0.0 = bisa diakses dari perangkat lain di jaringan yang sama
  if (!p_->svr.bind_to_port("0.0.0.0", p_->port)) return false;
  p_->thr = std::thread([this] { p_->svr.listen_after_bind(); });
  p_->svr.wait_until_ready();
  return true;
}

void Server::berhenti() {
  if (!p_) return;
  p_->svr.stop();
  if (p_->thr.joinable()) p_->thr.join();
}

}  // namespace cq
