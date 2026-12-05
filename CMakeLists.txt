cmake_minimum_required(VERSION 3.16)
project(cafetaria_queue VERSION 1.1.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Alamat version.json untuk pembaruan otomatis (kosong = fitur nonaktif), contoh:
#   cmake -S . -B build -DUPDATE_URL=https://raw.githubusercontent.com/USER/REPO/main/version.json
set(UPDATE_URL "" CACHE STRING "URL version.json untuk pembaruan otomatis")
configure_file(src/config.h.in ${CMAKE_BINARY_DIR}/generated/config.h @ONLY)

# ON  = tampilkan jendela aplikasi (webview)
# OFF = hanya server (buka http://127.0.0.1:8080/kasir.html lewat browser)
option(ENABLE_WEBVIEW "Bangun dengan jendela webview" ON)

# Windows: aplikasi berjalan tanpa jendela terminal (subsistem GUI). Nyalakan untuk debugging:
#   cmake -S . -B build -DSHOW_CONSOLE=ON
option(SHOW_CONSOLE "Windows: tampilkan jendela konsol" OFF)

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# --- cpp-httplib: server HTTP (header-only, tanpa OpenSSL/zlib) ---
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE    OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE  OFF CACHE BOOL "" FORCE)
FetchContent_Declare(httplib
  GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
  GIT_TAG        v0.69.0)

# --- nlohmann/json ---
FetchContent_Declare(json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG        v3.12.0)

# --- SQLiteCpp (sudah membawa SQLite sendiri) ---
set(SQLITECPP_RUN_CPPLINT  OFF CACHE BOOL "" FORCE)
set(SQLITECPP_RUN_CPPCHECK OFF CACHE BOOL "" FORCE)
set(SQLITECPP_BUILD_TESTS  OFF CACHE BOOL "" FORCE)
set(SQLITECPP_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SQLiteCpp
  GIT_REPOSITORY https://github.com/SRombauts/SQLiteCpp.git
  GIT_TAG        3.3.3)

FetchContent_MakeAvailable(httplib json SQLiteCpp)

if(ENABLE_WEBVIEW)
  FetchContent_Declare(webview
    GIT_REPOSITORY https://github.com/webview/webview.git
    GIT_TAG        0.12.0)
  FetchContent_MakeAvailable(webview)
endif()

add_executable(cafetaria
  src/main.cc
  src/antrean.cc
  src/database.cc
  src/layanan.cc
  src/server.cc
  src/updater.cc
  src/sha256.cc
  src/util.cc)

target_include_directories(cafetaria PRIVATE ${CMAKE_BINARY_DIR}/generated)

target_link_libraries(cafetaria PRIVATE
  httplib::httplib
  nlohmann_json::nlohmann_json
  SQLiteCpp)

if(ENABLE_WEBVIEW)
  target_compile_definitions(cafetaria PRIVATE CQ_USE_WEBVIEW=1)
  target_link_libraries(cafetaria PRIVATE webview::core)
endif()

# Tanpa jendela terminal di Windows. Hanya untuk build dengan jendela webview;
# mode server saja (ENABLE_WEBVIEW=OFF) tetap memakai konsol.
if(WIN32 AND ENABLE_WEBVIEW AND NOT SHOW_CONSOLE)
  if(MSVC)
    # Tetap memakai main() sebagai titik masuk
    target_link_options(cafetaria PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
  else()
    target_link_options(cafetaria PRIVATE -mwindows)
  endif()
endif()

# Salin folder ui/ ke samping file exe pada SETIAP build,
# jadi mengubah HTML/CSS/JS cukup dengan build ulang (tanpa compile C++).
add_custom_target(copy_ui ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_SOURCE_DIR}/ui $<TARGET_FILE_DIR:cafetaria>/ui
  COMMENT "Menyalin folder ui/")
add_dependencies(copy_ui cafetaria)   # salin setelah exe selesai dibangun
