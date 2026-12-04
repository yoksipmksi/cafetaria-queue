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
  return {{"nomor", p.nomor},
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

json keJson(const StatusUpdate& u) {
  return {{"aktif", u.aktif},
          {"versi_sekarang", u.versiSekarang},
          {"status", u.status},
          {"versi_baru", u.versiBaru},
          {"catatan", u.catatan},
          {"pesan", u.pesan},
          {"bisa_pasang", u.bisaPasang}};
}

void kirim(httplib::Response& res, int kode, const json& isi) {
  res.status = kode;
  res.set_header("Cache-Control", "no-store");
  res.set_content(isi.dump(), "application/json; charset=utf-8");
}

void kirimError(httplib::Response& res, int kode, const std::string& pesan) {
  kirim(res, kode, {{"error", pesan}});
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

std::optional<int> bacaNomor(const std::string& s) {
  if (s.empty() || s.size() > 9) return std::nullopt;
  return std::stoi(s);   // sudah dijamin hanya digit oleh pola rute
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
        kirimError(res, 500, pesan);
      });

  // Beranda: kasir ke kasir.html, HP pelanggan ke pesan.html
  svr.Get("/", [](const httplib::Request& req, httplib::Response& res) {
    res.set_redirect(dariKasir(req) ? "/kasir.html" : "/pesan.html");
  });

  // ---- Untuk semua ----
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

    try {
      Pesanan p = layanan.tambahPesanan(body["nama"].get<std::string>(), pilihan);
      kirim(res, 201, keJson(p));
    } catch (const KesalahanInput& e) {
      kirimError(res, 400, e.what());
    }
  });

  svr.Get(R"(/api/pesanan/(\d+))", [this](const httplib::Request& req, httplib::Response& res) {
    auto nomor = bacaNomor(req.matches[1]);
    auto st = nomor ? layanan.status(*nomor) : std::nullopt;
    if (!st) return kirimError(res, 404, "Pesanan tidak ditemukan.");
    json j = keJson(st->pesanan);
    j["didepan"] = st->didepan;
    kirim(res, 200, j);
  });

  // ---- Khusus kasir (127.0.0.1) ----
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
    auto nomor = bacaNomor(req.matches[1]);
    auto p = nomor ? layanan.selesaikan(*nomor) : std::nullopt;
    if (!p) return kirimError(res, 404, "Pesanan itu tidak sedang diproses.");
    kirim(res, 200, keJson(*p));
  });

  // ---- Pembaruan aplikasi (khusus kasir) ----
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
