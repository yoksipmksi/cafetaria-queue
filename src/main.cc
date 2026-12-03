// Sistem Antrean Pemesanan Makanan Cafet Kampus
// C++ (logika + server lokal) + HTML/CSS/JS (tampilan) lewat webview.
#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <string>
#include <thread>

#include "database.h"
#include "layanan.h"
#include "server.h"
#include "util.h"

#ifdef CQ_USE_WEBVIEW
#include "webview/webview.h"
#endif

namespace {

std::atomic<bool> gBerhenti{false};
void tanganiSinyal(int) { gBerhenti = true; }

struct Opsi {
  int port = 8080;
  cq::fs::path folderData;
  cq::fs::path folderUi;
  bool tanpaJendela = false;
  bool debug = false;
};

void tampilkanBantuan() {
  std::cout <<
    "Pemakaian: cafetaria [opsi]\n"
    "  --port N         port server (default 8080)\n"
    "  --data-dir PATH  folder database (default: folder data pengguna)\n"
    "  --ui-dir PATH    folder ui/ (default: dicari otomatis)\n"
    "  --no-window      jalankan server saja, buka lewat browser\n"
    "  --debug          aktifkan DevTools di jendela (klik kanan > Inspect)\n"
    "  --help           tampilkan bantuan ini\n";
}

bool bacaOpsi(int argc, char** argv, Opsi& o) {
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto nilai = [&](std::string& hasil) {
      if (i + 1 >= argc) return false;
      hasil = argv[++i];
      return true;
    };
    std::string v;
    if (a == "--port" && nilai(v)) {
      try { o.port = std::stoi(v); } catch (...) { return false; }
      if (o.port < 1 || o.port > 65535) return false;
    } else if (a == "--data-dir" && nilai(v)) { o.folderData = cq::fs::u8path(v); }
    else if (a == "--ui-dir" && nilai(v))   { o.folderUi = cq::fs::u8path(v); }
    else if (a == "--no-window") { o.tanpaJendela = true; }
    else if (a == "--debug")     { o.debug = true; }
    else { return false; }
  }
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  Opsi opsi;
  if (!bacaOpsi(argc, argv, opsi)) { tampilkanBantuan(); return 1; }

  try {
    // 1. Folder UI
    cq::fs::path ui = cq::cariFolderUi(opsi.folderUi);
    if (ui.empty()) {
      std::cerr << "Folder ui/ tidak ditemukan. Gunakan --ui-dir PATH.\n";
      return 1;
    }

    // 2. Database (buat folder data bila belum ada)
    cq::fs::path dataDir = opsi.folderData.empty() ? cq::folderData() : opsi.folderData;
    cq::fs::create_directories(dataDir);
    cq::Database db(dataDir / "antrean.db");

    // 3. Logika + server
    cq::Layanan layanan(db);
    cq::Server server(layanan, ui, opsi.port);
    if (!server.mulai()) {
      std::cerr << "Gagal membuka port " << opsi.port
                << ". Mungkin sudah dipakai; coba --port 8081.\n";
      return 1;
    }

    const std::string urlKasir = "http://127.0.0.1:" + std::to_string(opsi.port) + "/kasir.html";
    std::cout << "Data   : " << cq::fs::absolute(dataDir).string() << "\n"
              << "UI     : " << ui.string() << "\n"
              << "Kasir  : " << urlKasir << "\n"
              << "Pelanggan (satu jaringan Wi-Fi):\n";
    for (const auto& ip : cq::alamatLokal())
      std::cout << "  http://" << ip << ":" << opsi.port << "/pesan.html\n";
    std::cout.flush();

    // 4. Jendela webview (atau tunggu Ctrl+C jika --no-window)
    bool jendelaJalan = false;
#ifdef CQ_USE_WEBVIEW
    if (!opsi.tanpaJendela) {
      try {
        webview::webview w(opsi.debug, nullptr);
        w.set_title("Kasir Kafetaria Kampus");
        w.set_size(1200, 780, WEBVIEW_HINT_NONE);
        w.navigate(urlKasir);
        jendelaJalan = true;
        w.run();                       // berhenti saat jendela ditutup
      } catch (const std::exception& e) {
        std::cerr << "Jendela webview gagal dibuka: " << e.what() << "\n";
      }
    }
#endif
    if (!jendelaJalan) {
      std::cout << "Mode server saja. Buka " << urlKasir << " di browser. Tekan Ctrl+C untuk berhenti.\n";
      std::signal(SIGINT, tanganiSinyal);
      std::signal(SIGTERM, tanganiSinyal);
      while (!gBerhenti) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    server.berhenti();
  } catch (const std::exception& e) {
    std::cerr << "Kesalahan: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
