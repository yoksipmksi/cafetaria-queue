@echo off
rem Membangun versi Release, membuat installer (Inno Setup), dan menyiapkan
rem dist\version.json untuk fitur pembaruan otomatis.
rem
rem Prasyarat: project sudah pernah dikonfigurasi, misalnya
rem   cmake -S . -B build -G "Visual Studio 18 2026" -DUPDATE_URL=https://.../version.json
rem
rem Pengaturan opsional (environment variable):
rem   CQ_BUILD_DIR      lokasi exe, default build\Release (NMake/Ninja: build)
rem   CQ_DOWNLOAD_URL   alamat unduhan installer yang ditulis ke version.json
setlocal
cd /d "%~dp0.."

if not defined CQ_BUILD_DIR set "CQ_BUILD_DIR=build\Release"
if not defined CQ_DOWNLOAD_URL set "CQ_DOWNLOAD_URL=https://github.com/yoksipmksi/cafetaria-queue/releases/download/v1.0.0/CafetariaQueue-Setup.exe"

echo [1/3] Membangun versi Release...
cmake --build build --config Release
if errorlevel 1 goto gagal_build

set "APPVER="
for /f "delims=" %%v in ('"%CQ_BUILD_DIR%\cafetaria.exe" --version') do set "APPVER=%%v"
if not defined APPVER goto gagal_versi
echo Versi aplikasi: %APPVER%

echo [2/3] Membuat installer...
set "ISCC="
call :cari "D:\Inno Setup 7\ISCC.exe"
if not defined ISCC goto tanpa_inno

"%ISCC%" "/DAppVersion=%APPVER%" "/DBuildDir=..\%CQ_BUILD_DIR%" "installer\cafetaria.iss"
if errorlevel 1 goto gagal_inno

echo [3/3] Membuat version.json...
set "SHA="
for /f "skip=1 delims=" %%h in ('certutil -hashfile "dist\CafetariaQueue-Setup.exe" SHA256') do if not defined SHA set "SHA=%%h"
set "SHA=%SHA: =%"
if not defined SHA goto gagal_hash

>  "dist\version.json" echo {
>> "dist\version.json" echo   "version": "%APPVER%",
>> "dist\version.json" echo   "url": "%CQ_DOWNLOAD_URL%",
>> "dist\version.json" echo   "sha256": "%SHA%",
>> "dist\version.json" echo   "catatan": "Tulis ringkasan perubahan di sini"
>> "dist\version.json" echo }

echo.
echo Selesai:
echo   dist\CafetariaQueue-Setup.exe
echo   dist\version.json
echo %CQ_DOWNLOAD_URL% | findstr /c:"GANTI-DENGAN" > nul
if not errorlevel 1 echo PERHATIAN: buka dist\version.json lalu ganti isi "url" dan "catatan".
exit /b 0

:cari
if not defined ISCC if exist "%~1" set "ISCC=%~1"
exit /b 0

:gagal_build
echo.
echo Build gagal. Pastikan project sudah dikonfigurasi dengan perintah cmake -S . -B build
exit /b 1

:gagal_versi
echo.
echo Tidak bisa membaca versi dari %CQ_BUILD_DIR%\cafetaria.exe. Cek lokasi exe (CQ_BUILD_DIR).
exit /b 1

:tanpa_inno
echo.
echo Inno Setup tidak ditemukan. Pasang dari jrsoftware.org, lalu coba lagi.
exit /b 1

:gagal_inno
echo.
echo Pembuatan installer gagal. Baca pesan error di atas.
exit /b 1

:gagal_hash
echo.
echo Gagal menghitung SHA-256 installer dengan certutil.
exit /b 1
