#include "util.h"

#include <cstdlib>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <windows.h>
#elif defined(__APPLE__)
  #include <arpa/inet.h>
  #include <ifaddrs.h>
  #include <mach-o/dyld.h>
  #include <net/if.h>
#else
  #include <arpa/inet.h>
  #include <ifaddrs.h>
  #include <net/if.h>
#endif

namespace cq {

fs::path folderExe() {
#if defined(_WIN32)
  wchar_t buf[MAX_PATH * 4];
  DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
  if (n == 0) return fs::current_path();
  return fs::path(std::wstring(buf, n)).parent_path();
#elif defined(__APPLE__)
  uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::string buf(size, '\0');
  if (_NSGetExecutablePath(buf.data(), &size) != 0) return fs::current_path();
  return fs::weakly_canonical(fs::path(buf.c_str())).parent_path();
#else
  std::error_code ec;
  fs::path p = fs::read_symlink("/proc/self/exe", ec);
  return ec ? fs::current_path() : p.parent_path();
#endif
}

fs::path folderData() {
#if defined(_WIN32)
  if (const wchar_t* d = _wgetenv(L"APPDATA")) return fs::path(d) / "CafetariaQueue";
  return folderExe() / "data";
#elif defined(__APPLE__)
  if (const char* h = std::getenv("HOME"))
    return fs::path(h) / "Library" / "Application Support" / "CafetariaQueue";
  return folderExe() / "data";
#else
  if (const char* x = std::getenv("XDG_DATA_HOME")) return fs::path(x) / "cafetaria-queue";
  if (const char* h = std::getenv("HOME")) return fs::path(h) / ".local" / "share" / "cafetaria-queue";
  return folderExe() / "data";
#endif
}

fs::path cariFolderUi(const fs::path& override_) {
  std::vector<fs::path> kandidat;
  if (!override_.empty()) kandidat.push_back(override_);
  kandidat.push_back(folderExe() / "ui");
  kandidat.push_back(fs::current_path() / "ui");
  kandidat.push_back(folderExe() / ".." / "ui");
  kandidat.push_back(folderExe() / ".." / ".." / "ui");
  for (const auto& k : kandidat) {
    std::error_code ec;
    if (fs::exists(k / "kasir.html", ec)) return fs::weakly_canonical(k, ec);
  }
  return {};
}

static bool alamatBerguna(const std::string& ip) {
  return ip.rfind("127.", 0) != 0 && ip.rfind("169.254.", 0) != 0 && ip != "0.0.0.0";
}

std::vector<std::string> alamatLokal() {
  std::vector<std::string> hasil;
  auto tambah = [&](const std::string& ip) {
    if (!alamatBerguna(ip)) return;
    for (const auto& x : hasil) if (x == ip) return;
    hasil.push_back(ip);
  };

#if defined(_WIN32)
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return hasil;
  char host[256] = {0};
  if (gethostname(host, sizeof(host) - 1) == 0) {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(host, nullptr, &hints, &res) == 0) {
      for (addrinfo* p = res; p; p = p->ai_next) {
        char ip[INET_ADDRSTRLEN] = {0};
        auto* sa = reinterpret_cast<sockaddr_in*>(p->ai_addr);
        if (inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip))) tambah(ip);
      }
      freeaddrinfo(res);
    }
  }
  WSACleanup();
#else
  ifaddrs* daftar = nullptr;
  if (getifaddrs(&daftar) == 0) {
    for (ifaddrs* p = daftar; p; p = p->ifa_next) {
      if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
      if (!(p->ifa_flags & IFF_UP) || (p->ifa_flags & IFF_LOOPBACK)) continue;
      char ip[INET_ADDRSTRLEN] = {0};
      auto* sa = reinterpret_cast<sockaddr_in*>(p->ifa_addr);
      if (inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip))) tambah(ip);
    }
    freeifaddrs(daftar);
  }
#endif
  return hasil;
}

std::string trim(const std::string& s) {
  const char* spasi = " \t\r\n";
  auto a = s.find_first_not_of(spasi);
  if (a == std::string::npos) return "";
  auto b = s.find_last_not_of(spasi);
  return s.substr(a, b - a + 1);
}

}  // namespace cq
