#include "updater.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <fstream>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <thread>
#include <vector>

#include "sha256.h"
#include "util.h"

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#else
  #include <fcntl.h>
  #include <sys/wait.h>
  #include <unistd.h>
#endif

namespace cq {

namespace fs = std::filesystem;
using json = nlohmann::json;

// ====================== Fungsi bantu murni ======================

static std::optional<std::vector<int>> uraiVersi(const std::string& s) {
  std::vector<int> hasil;
  size_t i = 0;
  if (s.empty()) return std::nullopt;
  while (true) {
    size_t j = i;
    long n = 0;
    while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) {
      n = n * 10 + (s[j] - '0');
      if (n > 1000000) return std::nullopt;
      ++j;
    }
    if (j == i) return std::nullopt;
    hasil.push_back(static_cast<int>(n));
    if (j == s.size()) break;
    if (s[j] != '.' || hasil.size() >= 4) return std::nullopt;
    i = j + 1;
  }
  return hasil;
}

bool versiLebihBaru(const std::string& baru, const std::string& lama) {
  auto a = uraiVersi(baru);
  auto b = uraiVersi(lama);
  if (!a || !b) return false;
  const size_t n = std::max(a->size(), b->size());
  a->resize(n, 0);
  b->resize(n, 0);
  return *a > *b;   // perbandingan leksikografis per bagian angka
}

bool urlUnduhanAman(const std::string& url) {
  if (url.size() < 12 || url.size() > 2048) return false;
  const bool https = url.rfind("https://", 0) == 0;
  // http hanya untuk komputer ini sendiri (pengujian lokal).
  const bool lokal = url.rfind("http://127.0.0.1:", 0) == 0 || url.rfind("http://localhost:", 0) == 0;
  if (!https && !lokal) return false;
  for (unsigned char c : url) {
    if (c <= 0x20 || c >= 0x7f) return false;
    if (std::strchr("\"'`\\<>^|{}@", c)) return false;
  }
  return true;
}

// ====================== Menjalankan proses (tanpa shell) ======================

#if defined(_WIN32)

static std::wstring keWide(const std::string& s) {
  if (s.empty()) return L"";
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring w(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
  return w;
}

// Aturan pengutipan argumen baris perintah Windows.
static std::wstring kutip(const std::wstring& a) {
  if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) return a;
  std::wstring r = L"\"";
  size_t garisMiring = 0;
  for (wchar_t c : a) {
    if (c == L'\\') { ++garisMiring; r += c; }
    else if (c == L'"') { r.append(garisMiring + 1, L'\\'); r += L'"'; garisMiring = 0; }
    else { garisMiring = 0; r += c; }
  }
  r.append(garisMiring, L'\\');
  r += L'"';
  return r;
}

// Mengembalikan kode keluar proses, atau -1 jika gagal dijalankan.
// tiapJeda (opsional) dipanggil sekitar 4 kali per detik selama proses berjalan.
static int jalankanProses(const std::vector<std::string>& argv,
                          const std::function<void()>& tiapJeda = nullptr) {
  std::wstring cmd;
  for (const auto& a : argv) {
    if (!cmd.empty()) cmd += L' ';
    cmd += kutip(keWide(a));
  }
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                      nullptr, nullptr, &si, &pi))
    return -1;
  DWORD tunggu;
  while ((tunggu = WaitForSingleObject(pi.hProcess, 250)) == WAIT_TIMEOUT) {
    if (tiapJeda) tiapJeda();
  }
  DWORD kode = static_cast<DWORD>(-1);
  if (tunggu == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &kode);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return static_cast<int>(kode);
}

// Jalankan installer senyap dan lepaskan dari aplikasi ini.
// /NORESTART: jangan pernah me-restart komputer secara diam-diam.
// /LOG: catatan pemasangan, untuk memeriksa jika pembaruan gagal tanpa pesan.
static bool luncurkanInstaller(const fs::path& installer, const fs::path& berkasLog, std::string& galat) {
  std::wstring cmd = kutip(installer.wstring()) +
                     L" /SILENT /NOCANCEL /SUPPRESSMSGBOXES /CLOSEAPPLICATIONS /NORESTART /UPDATE=1 /LOG=" +
                     kutip(berkasLog.wstring());
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(installer.c_str(), cmd.data(), nullptr, nullptr, FALSE,
                      DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &si, &pi)) {
    galat = "Installer tidak bisa dijalankan (kode Windows " + std::to_string(GetLastError()) + ").";
    return false;
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

static std::string cariCurl(std::string& galat) {
  wchar_t sys[MAX_PATH];
  UINT n = GetSystemDirectoryW(sys, MAX_PATH);
  if (n == 0 || n >= MAX_PATH) { galat = "Folder sistem Windows tidak ditemukan."; return ""; }
  fs::path curl = fs::path(sys) / "curl.exe";
  std::error_code ec;
  if (!fs::exists(curl, ec)) {
    galat = "curl.exe tidak ditemukan (butuh Windows 10 versi 1803 ke atas).";
    return "";
  }
  return curl.u8string();
}

#else  // POSIX

static int jalankanProses(const std::vector<std::string>& argv,
                          const std::function<void()>& tiapJeda = nullptr) {
  std::vector<char*> a;
  for (const auto& s : argv) a.push_back(const_cast<char*>(s.c_str()));
  a.push_back(nullptr);
  pid_t pid = fork();
  if (pid < 0) return -1;
  if (pid == 0) {
    int dn = open("/dev/null", O_WRONLY);
    if (dn >= 0) { dup2(dn, 1); dup2(dn, 2); }
    execvp(a[0], a.data());
    _exit(127);
  }
  int st = 0;
  while (true) {
    const pid_t r = waitpid(pid, &st, WNOHANG);
    if (r == pid) break;
    if (r < 0) return -1;
    if (tiapJeda) tiapJeda();
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
  }
  return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static std::string cariCurl(std::string&) { return "curl"; }

#endif

// ====================== Updater ======================

struct Updater::Inti {
  enum class Perintah { Tidak, Periksa, Pasang };

  explicit Inti(KonfigUpdate k) : konfig(std::move(k)) {
    st.aktif = !konfig.urlVersi.empty();
    st.versiSekarang = konfig.versiSekarang;
#if defined(_WIN32)
    st.bisaPasang = true;
#endif
  }

  KonfigUpdate konfig;
  mutable std::mutex m;
  std::condition_variable cv;
  bool berhenti = false;
  Perintah perintah = Perintah::Tidak;
  StatusUpdate st;
  std::string urlInstaller, sha256;
  long long ukuranInstaller = 0;          // dari version.json (opsional); 0 = tidak diketahui

  void setStatus(const std::string& status, const std::string& pesan = "") {
    {
      std::lock_guard<std::mutex> kunci(m);
      st.status = status;
      st.pesan = pesan;
    }
    if (status.rfind("gagal", 0) == 0 || status == "memasang")
      catat("pembaruan: " + status + (pesan.empty() ? "" : " - " + pesan));
  }

  void loop(int tundaDetik);
  void periksa();
  void pasangSekarang();
  // lapor (opsional): dipanggil berkala dengan ukuran berkas sementara yang sudah terunduh.
  bool unduh(const std::string& url, const fs::path& tujuan, long maksByte, int timeoutDetik,
             std::string& galat, const std::function<void(uintmax_t)>& lapor = nullptr);
};

static std::string pesanCurl(int kode) {
  switch (kode) {
    case 6: case 7: return "Tidak bisa terhubung ke server pembaruan (periksa koneksi internet).";
    case 28: return "Waktu habis saat menghubungi server pembaruan.";
    case 22: return "Server menolak permintaan atau berkas tidak ditemukan.";
    case 63: return "Berkas terlalu besar.";
    case 35: case 51: case 58: case 60: case 77: case 82: case 83:
      return "Koneksi aman (HTTPS) ke server gagal.";
    case 127: case -1: return "Program curl tidak bisa dijalankan.";
    default: return "Pengunduhan gagal (kode curl " + std::to_string(kode) + ").";
  }
}

bool Updater::Inti::unduh(const std::string& url, const fs::path& tujuan, long maksByte,
                          int timeoutDetik, std::string& galat,
                          const std::function<void(uintmax_t)>& lapor) {
  if (!urlUnduhanAman(url)) { galat = "Alamat unduhan tidak aman atau tidak valid."; return false; }
  const std::string curl = cariCurl(galat);
  if (curl.empty()) return false;

  fs::path sementara = tujuan;
  sementara += ".part";
  std::error_code ec;
  fs::remove(sementara, ec);

  const bool https = url.rfind("https://", 0) == 0;
  std::vector<std::string> a = {
      curl, "-fsSL",
      "--proto", https ? "=https" : "=http",
      "--proto-redir", "=https",
      "--max-redirs", "5",
      "--connect-timeout", "10",
      "--max-time", std::to_string(timeoutDetik),
      "--max-filesize", std::to_string(maksByte),
      "-A", "CafetariaQueue/" + konfig.versiSekarang,
#if defined(_WIN32)
      // Pemeriksaan pencabutan sertifikat Schannel sering gagal di jaringan kampus/proxy.
      // Keutuhan berkas tetap dijaga HTTPS dan pemeriksaan SHA-256.
      "--ssl-no-revoke",
#endif
      "-o", sementara.u8string(),
      "--url", url};

  // Kemajuan = ukuran berkas sementara yang sedang ditulis curl.
  const std::function<void()> tiapJeda = [&] {
    if (!lapor) return;
    std::error_code e;
    const auto n = fs::file_size(sementara, e);
    if (!e) lapor(n);
  };

  const int kode = jalankanProses(a, tiapJeda);
  if (kode != 0) {
    fs::remove(sementara, ec);
    galat = pesanCurl(kode);
    return false;
  }
  const auto ukuran = fs::file_size(sementara, ec);
  if (ec || ukuran == 0 || ukuran > static_cast<uintmax_t>(maksByte)) {
    fs::remove(sementara, ec);
    galat = "Berkas unduhan kosong atau terlalu besar.";
    return false;
  }
  fs::remove(tujuan, ec);
  fs::rename(sementara, tujuan, ec);
  if (ec) { galat = "Gagal menyimpan berkas unduhan."; return false; }
  if (lapor) lapor(ukuran);
  return true;
}

void Updater::Inti::periksa() {
  setStatus("memeriksa");
  std::error_code ec;
  fs::create_directories(konfig.folderUnduh, ec);
  const fs::path berkas = konfig.folderUnduh / "version.json";

  std::string galat;
  if (!unduh(konfig.urlVersi, berkas, 64 * 1024, 15, galat)) {
    setStatus("gagal_periksa", galat);
    return;
  }
  std::ifstream in(berkas, std::ios::binary);
  std::string isi((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  in.close();
  fs::remove(berkas, ec);

  json j = json::parse(isi, nullptr, false);
  if (j.is_discarded() || !j.is_object() || !j.value("version", json()).is_string() ||
      !j.value("url", json()).is_string() || !j.value("sha256", json()).is_string()) {
    setStatus("gagal_periksa", "Isi version.json tidak valid.");
    return;
  }
  const std::string versi = j["version"].get<std::string>();
  const std::string url = j["url"].get<std::string>();
  std::string sha = j["sha256"].get<std::string>();
  std::transform(sha.begin(), sha.end(), sha.begin(), [](unsigned char c) { return std::tolower(c); });
  std::string catatan;
  if (j.contains("catatan") && j["catatan"].is_string()) catatan = j["catatan"].get<std::string>();
  if (catatan.size() > 300) catatan.resize(300);

  // "ukuran" (byte) opsional: dipakai untuk menghitung persen unduhan dan memeriksa ukuran akhir.
  long long ukuranBerkas = 0;
  bool ukuranValid = true;
  if (j.contains("ukuran")) {
    ukuranValid = j["ukuran"].is_number_integer();
    if (ukuranValid) {
      ukuranBerkas = j["ukuran"].get<long long>();
      ukuranValid = ukuranBerkas > 0 && ukuranBerkas <= 300LL * 1024 * 1024;
    }
  }

  const bool shaValid = sha.size() == 64 &&
      std::all_of(sha.begin(), sha.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
  if (!uraiVersi(versi) || !urlUnduhanAman(url) || !shaValid || !ukuranValid) {
    setStatus("gagal_periksa", "Data pembaruan di version.json tidak valid atau tidak aman.");
    return;
  }

  std::lock_guard<std::mutex> kunci(m);
  if (!versiLebihBaru(versi, konfig.versiSekarang)) {
    st.status = "tidak_ada";
    st.pesan.clear();
    st.versiBaru.clear();
    st.catatan.clear();
    return;
  }
  st.status = "tersedia";
  st.pesan.clear();
  st.versiBaru = versi;
  st.catatan = catatan;
  urlInstaller = url;
  sha256 = sha;
  ukuranInstaller = ukuranBerkas;
  st.totalByte = ukuranBerkas;
  st.unduhByte = 0;
  st.persen = -1;
}

void Updater::Inti::pasangSekarang() {
  std::string url, sha, versi;
  long long total = 0;
  {
    std::lock_guard<std::mutex> kunci(m);
    url = urlInstaller;
    sha = sha256;
    versi = st.versiBaru;
    total = ukuranInstaller;
    st.unduhByte = 0;
    st.totalByte = total;
    st.persen = total > 0 ? 0 : -1;
  }
  std::error_code ec;
  fs::create_directories(konfig.folderUnduh, ec);

  // Buang sisa unduhan lama.
  for (const auto& e : fs::directory_iterator(konfig.folderUnduh, ec)) {
    const auto ext = e.path().extension().string();
    if (ext == ".exe" || ext == ".part") fs::remove(e.path(), ec);
  }

  const fs::path tujuan = konfig.folderUnduh / ("CafetariaQueue-Setup-" + versi + ".exe");
  std::string galat;
  // Selama unduhan berjalan, tahan di 99% sampai berkasnya benar-benar selesai.
  const auto lapor = [this](uintmax_t n) {
    std::lock_guard<std::mutex> kunci(m);
    st.unduhByte = static_cast<long long>(n);
    st.persen = st.totalByte > 0
                    ? static_cast<int>(std::min<long long>(99, st.unduhByte * 100 / st.totalByte))
                    : -1;
  };
  if (!unduh(url, tujuan, 300L * 1024 * 1024, 900, galat, lapor)) {
    setStatus("gagal_pasang", galat);
    return;
  }

  // Ukuran akhir harus sama dengan yang diumumkan (jika ada), sebelum menghitung SHA-256.
  std::error_code ecUkuran;
  const auto ukuranAkhir = fs::file_size(tujuan, ecUkuran);
  if (total > 0 && (ecUkuran || static_cast<long long>(ukuranAkhir) != total)) {
    fs::remove(tujuan, ec);
    setStatus("gagal_pasang",
              "Ukuran berkas unduhan (" + std::to_string(ecUkuran ? 0 : static_cast<long long>(ukuranAkhir)) +
              " byte) tidak sama dengan yang tertulis di version.json (" + std::to_string(total) + " byte).");
    return;
  }
  {
    std::lock_guard<std::mutex> kunci(m);
    st.unduhByte = static_cast<long long>(ukuranAkhir);
    st.persen = total > 0 ? 100 : -1;
  }

  setStatus("memverifikasi");
  if (sha256Berkas(tujuan) != sha) {
    fs::remove(tujuan, ec);
    setStatus("gagal_pasang", "Berkas unduhan tidak cocok dengan checksum SHA-256. Pembaruan dibatalkan.");
    return;
  }

  setStatus("memasang");
#if defined(_WIN32)
  const fs::path logInstaller = konfig.folderUnduh / "setup.log";
  catat("Pembaruan: menjalankan installer " + tujuan.u8string() + " (log: " + logInstaller.u8string() + ")");
  if (!luncurkanInstaller(tujuan, logInstaller, galat)) {
    setStatus("gagal_pasang", galat);
    return;
  }
  // Jeda singkat agar installer sempat mulai, lalu tutup aplikasi ini supaya berkasnya bisa diganti.
  std::this_thread::sleep_for(std::chrono::milliseconds(500));
  if (konfig.keluarAplikasi) konfig.keluarAplikasi();
  // Jaring pengaman: jika proses ini masih hidup 15 detik kemudian, penutupan gagal.
  // Beri tahu kasir agar menutup manual (installer sudah berjalan dan menunggu).
  std::this_thread::sleep_for(std::chrono::seconds(15));
  setStatus("memasang",
            "Aplikasi belum menutup sendiri. Tutup aplikasi ini secara manual agar pembaruan bisa selesai "
            "(installer sudah berjalan).");
#else
  setStatus("gagal_pasang",
            "Pemasangan otomatis hanya untuk Windows. Berkas sudah terunduh dan terverifikasi: " +
                tujuan.u8string());
#endif
}

void Updater::Inti::loop(int tundaDetik) {
  std::unique_lock<std::mutex> kunci(m);
  // Tunda awal agar tidak memperlambat saat aplikasi baru dibuka.
  cv.wait_for(kunci, std::chrono::seconds(tundaDetik),
              [&] { return berhenti || perintah != Perintah::Tidak; });
  if (berhenti) return;
  if (perintah == Perintah::Tidak) perintah = Perintah::Periksa;   // pemeriksaan otomatis pertama

  while (!berhenti) {
    if (perintah == Perintah::Tidak) {
      const bool adaPerintah = cv.wait_for(kunci, std::chrono::hours(6),
                                           [&] { return berhenti || perintah != Perintah::Tidak; });
      if (berhenti) break;
      if (!adaPerintah) perintah = Perintah::Periksa;              // periksa ulang berkala
      continue;
    }
    const Perintah p = perintah;
    perintah = Perintah::Tidak;
    kunci.unlock();
    // Exception yang lolos dari thread latar akan mematikan seluruh aplikasi kasir,
    // jadi apa pun yang salah di sini harus berhenti menjadi status galat saja.
    const char* statusGagal = (p == Perintah::Periksa) ? "gagal_periksa" : "gagal_pasang";
    try {
      if (p == Perintah::Periksa) periksa();
      else pasangSekarang();
    } catch (const std::exception& e) {
      setStatus(statusGagal, std::string("Kesalahan tak terduga: ") + e.what());
    } catch (...) {
      setStatus(statusGagal, "Kesalahan tak terduga.");
    }
    kunci.lock();
  }
}

Updater::Updater(KonfigUpdate konfig) : p_(std::make_shared<Inti>(std::move(konfig))) {}

Updater::~Updater() {
  {
    std::lock_guard<std::mutex> kunci(p_->m);
    p_->berhenti = true;
  }
  p_->cv.notify_all();
  // Thread latar sengaja tidak di-join: unduhan yang sedang berjalan tidak boleh
  // menahan aplikasi saat ditutup. Thread memegang p_ sendiri, jadi aman.
}

void Updater::mulai(int tundaDetik) {
  if (!p_->st.aktif) return;
  auto inti = p_;
  std::thread([inti, tundaDetik] { inti->loop(tundaDetik); }).detach();
}

void Updater::periksaSekarang() {
  std::lock_guard<std::mutex> kunci(p_->m);
  if (!p_->st.aktif) return;
  const auto& s = p_->st.status;
  if (s == "memeriksa" || s == "mengunduh" || s == "memverifikasi" || s == "memasang") return;   // sedang sibuk
  p_->perintah = Inti::Perintah::Periksa;
  p_->st.status = "memeriksa";
  p_->st.pesan.clear();
  p_->cv.notify_all();
}

bool Updater::pasang(std::string& galat) {
  std::lock_guard<std::mutex> kunci(p_->m);
  if (!p_->st.aktif) { galat = "Fitur pembaruan belum dikonfigurasi."; return false; }
  const auto& s = p_->st.status;
  if ((s != "tersedia" && s != "gagal_pasang") || p_->urlInstaller.empty()) {
    galat = "Belum ada pembaruan yang siap dipasang.";
    return false;
  }
  p_->perintah = Inti::Perintah::Pasang;
  p_->st.status = "mengunduh";
  p_->st.pesan.clear();
  p_->cv.notify_all();
  return true;
}

StatusUpdate Updater::status() const {
  std::lock_guard<std::mutex> kunci(p_->m);
  return p_->st;
}

}  // namespace cq
