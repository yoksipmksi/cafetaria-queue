// Sistem Antrean Pemesanan Makanan Cafet Kampus
// C++ (logika + server lokal) + HTML/CSS/JS (tampilan) lewat webview.
#include <atomic>
#include <chrono>
#include <csignal>
#include <functional>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

#include "config.h"
#include "database.h"
#include "layanan.h"
#include "server.h"
#include "updater.h"
#include "util.h"

#ifdef CQ_USE_WEBVIEW
#include "webview/webview.h"
#endif

namespace {

std::atomic<bool> gBerhenti{false};
std::mutex gTutupMtx;
std::function<void()> gTutupJendela;   // diisi saat jendela webview dibuat

void tanganiSinyal(int) { gBerhenti = true; }

// Dipanggil dari thread lain (mis. updater) untuk menutup aplikasi dengan rapi.
void mintaKeluar() {
  gBerhenti = true;
  std::lock_guard<std::mutex> kunci(gTutupMtx);
  if (gTutupJendela) gTutupJendela();
}

struct Opsi {
  int port = 8080;
  cq::fs::path folderData;
  cq::fs::path folderUi;
  std::string urlUpdate = CQ_UPDATE_URL;
  bool tanpaJendela = false;
  bool tanpaUpdate = false;
  bool debug = false;
  bool tampilkanVersi = false;
};

void tampilkanBantuan() {
  std::cout <<
    "Pemakaian: cafetaria [opsi]\n"
    "  --port N         port server (default 8080)\n"
    "  --data-dir PATH  folder database (default: folder data pengguna)\n"
    "  --ui-dir PATH    folder ui/ (default: dicari otomatis)\n"
    "  --update-url URL alamat version.json untuk pembaruan (menimpa bawaan)\n"
    "  --no-update      nonaktifkan pemeriksaan pembaruan\n"
    "  --no-window      jalankan server saja, buka lewat browser\n"
    "  --debug          aktifkan DevTools di jendela (klik kanan > Inspect)\n"
    "  --version        tampilkan versi lalu keluar\n"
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
    else if (a == "--ui-dir" && nilai(v))     { o.folderUi = cq::fs::u8path(v); }
    else if (a == "--update-url" && nilai(v)) { o.urlUpdate = v; }
    else if (a == "--no-update") { o.tanpaUpdate = true; }
    else if (a == "--no-window") { o.tanpaJendela = true; }
    else if (a == "--debug")     { o.debug = true; }
    else if (a == "--version")   { o.tampilkanVersi = true; }
    else { return false; }
  }
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  cq::sambungkanKonsolInduk();
  Opsi opsi;
  if (!bacaOpsi(argc, argv, opsi)) { tampilkanBantuan(); return 1; }
  if (opsi.tampilkanVersi) { std::cout << CQ_VERSION << "\n"; return 0; }

  try {
    // 1. Folder UI
    cq::fs::path ui = cq::cariFolderUi(opsi.folderUi);
    if (ui.empty()) {
      cq::tampilkanGalat("Folder ui/ tidak ditemukan. Pasang ulang aplikasi, atau gunakan --ui-dir PATH.");
      return 1;
    }

    // 2. Database (buat folder data bila belum ada)
    cq::fs::path dataDir = opsi.folderData.empty() ? cq::folderData() : opsi.folderData;
    cq::fs::create_directories(dataDir);
    cq::aturFileLog(dataDir / "aplikasi.log");
    cq::catat(std::string("Aplikasi dimulai, versi ") + CQ_VERSION);
    cq::Database db(dataDir / "antrean.db");

    // 3. Logika, pembaruan, server (urutan penting: server dihancurkan lebih dulu)
    cq::Layanan layanan(db);

    cq::KonfigUpdate konfigUpdate;
    konfigUpdate.urlVersi = opsi.tanpaUpdate ? "" : opsi.urlUpdate;
    konfigUpdate.versiSekarang = CQ_VERSION;
    konfigUpdate.folderUnduh = cq::fs::temp_directory_path() / "CafetariaQueue-update";
    konfigUpdate.keluarAplikasi = mintaKeluar;
    cq::Updater updater(konfigUpdate);

    cq::Server server(layanan, updater, ui, opsi.port);
    if (!server.mulai()) {
      cq::tampilkanGalat("Gagal membuka port " + std::to_string(opsi.port) +
                         ". Kemungkinan aplikasi ini sudah terbuka, atau port dipakai program lain. "
                         "Tutup aplikasi yang lama, atau jalankan dengan --port 8081.");
      return 1;
    }
    updater.mulai(5);   // periksa pembaruan di latar belakang (diam jika offline)

    const std::string urlKasir = "http://127.0.0.1:" + std::to_string(opsi.port) + "/kasir.html";
    std::cout << "Versi  : " << CQ_VERSION << "\n"
              << "Data   : " << cq::fs::absolute(dataDir).string() << "\n"
              << "UI     : " << ui.string() << "\n"
              << "Kasir  : " << urlKasir << "\n"
              << "Update : " << (konfigUpdate.urlVersi.empty() ? "nonaktif" : konfigUpdate.urlVersi) << "\n"
              << "Pelanggan (satu jaringan Wi-Fi):\n";
    for (const auto& ip : cq::alamatLokal())
      std::cout << "  http://" << ip << ":" << opsi.port << "/pesan.html\n";
    std::cout.flush();
    cq::catat("Server berjalan di port " + std::to_string(opsi.port));

    // 4. Jendela webview (atau tunggu Ctrl+C jika --no-window)
    bool jendelaJalan = false;
#ifdef CQ_USE_WEBVIEW
    if (!opsi.tanpaJendela) {
      try {
        webview::webview w(opsi.debug, nullptr);
        w.set_title("Kasir Kafetaria Kampus");
        w.set_size(1200, 780, WEBVIEW_HINT_NONE);
        w.navigate(urlKasir);
        {
          std::lock_guard<std::mutex> kunci(gTutupMtx);
          // Di Windows terminate() hanya memanggil PostQuitMessage untuk thread pemanggil, jadi
          // dari thread lain tidak berefek. dispatch() menjalankannya di thread jendela (aman).
          gTutupJendela = [&w] {
            try { w.dispatch([&w] { w.terminate(); }); } catch (...) {}
          };
        }
        jendelaJalan = true;
        w.run();                       // berhenti saat jendela ditutup
        {
          std::lock_guard<std::mutex> kunci(gTutupMtx);
          gTutupJendela = nullptr;
        }
      } catch (const std::exception& e) {
        cq::catat(std::string("Jendela webview gagal dibuka: ") + e.what());
        std::cerr << "Jendela webview gagal dibuka: " << e.what() << "\n";
      }
    }
#endif
#if defined(_WIN32)
    // Aplikasi Windows tidak punya konsol: tanpa jendela, program akan berjalan tak terlihat.
    // Jadi jika jendela gagal dibuka, beri tahu pengguna lalu berhenti.
    if (!jendelaJalan && !opsi.tanpaJendela) {
      cq::tampilkanGalat("Jendela aplikasi tidak bisa dibuka. Pastikan WebView2 Runtime sudah terpasang "
                         "(https://developer.microsoft.com/microsoft-edge/webview2/), lalu coba lagi.");
      server.berhenti();
      return 1;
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
    cq::tampilkanGalat(std::string("Kesalahan: ") + e.what());
    return 1;
  }
  cq::catat("Aplikasi ditutup");
  return 0;
}
