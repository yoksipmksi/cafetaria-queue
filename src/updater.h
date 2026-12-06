#pragma once
// Pembaruan otomatis. Aplikasi tetap berjalan offline; pemeriksaan dilakukan
// di thread latar dan kegagalan jaringan tidak mengganggu apa pun.
//
// Alur:  version.json  ->  bandingkan versi  ->  (kasir setuju)  ->  unduh installer
//        ->  cek SHA-256  ->  jalankan installer senyap  ->  aplikasi menutup diri.
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace cq {

struct KonfigUpdate {
  std::string urlVersi;                    // alamat version.json; kosong = nonaktif
  std::string versiSekarang;               // mis. "1.0.0"
  std::filesystem::path folderUnduh;       // folder sementara untuk berkas unduhan
  std::function<void()> keluarAplikasi;    // dipanggil setelah installer berjalan
};

struct StatusUpdate {
  bool aktif = false;                      // URL sudah dikonfigurasi
  std::string versiSekarang;
  // idle | memeriksa | tidak_ada | tersedia | mengunduh | memverifikasi | memasang
  // | gagal_periksa | gagal_pasang
  std::string status = "idle";
  std::string versiBaru;
  std::string catatan;
  std::string pesan;                       // penjelasan galat
  bool bisaPasang = false;                 // pemasangan otomatis didukung (Windows)
  // Kemajuan unduhan installer. persen = -1 jika ukuran total tidak diketahui
  // (version.json tanpa kolom "ukuran"); unduhByte tetap terisi.
  long long unduhByte = 0;
  long long totalByte = 0;
  int persen = -1;
};

class Updater {
 public:
  explicit Updater(KonfigUpdate konfig);
  ~Updater();

  // Mulai thread latar: periksa sekali setelah tunda, lalu berkala (6 jam).
  void mulai(int tundaDetik);

  // Periksa sekarang (asinkron). Abaikan jika sedang mengunduh/memasang.
  void periksaSekarang();

  // Unduh dan pasang versi yang tersedia (asinkron). false jika belum bisa.
  bool pasang(std::string& galat);

  StatusUpdate status() const;

 private:
  struct Inti;                             // keadaan bersama dengan thread latar
  std::shared_ptr<Inti> p_;
};

// Fungsi bantu (dibuka agar bisa diuji).
bool versiLebihBaru(const std::string& baru, const std::string& lama);
bool urlUnduhanAman(const std::string& url);

}  // namespace cq
