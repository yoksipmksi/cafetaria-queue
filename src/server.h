#pragma once
// Server HTTP lokal: menyajikan folder ui/ dan API JSON.
// Dipakai oleh jendela kasir (127.0.0.1) dan HP pelanggan (alamat LAN).
#include <filesystem>
#include <memory>

#include "layanan.h"
#include "updater.h"

namespace cq {

class Server {
 public:
  Server(Layanan& layanan, Updater& updater, std::filesystem::path folderUi, int port);
  ~Server();

  // Buka port lalu jalankan di thread terpisah. false jika port gagal dibuka.
  bool mulai();
  void berhenti();

 private:
  struct Impl;                    // httplib disembunyikan di server.cc
  std::unique_ptr<Impl> p_;
};

}  // namespace cq
