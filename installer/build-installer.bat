@echo off
rem Membangun versi Release lalu membuat installer dengan Inno Setup.
rem Prasyarat: project sudah pernah dikonfigurasi, misalnya
rem   cmake -S . -B build -G "Visual Studio 18 2026"
setlocal
cd /d "%~dp0.."

echo [1/2] Membangun versi Release...
cmake --build build --config Release
if errorlevel 1 goto gagal_build

echo [2/2] Membuat installer...
set "ISCC="
call :cari "%LOCALAPPDATA%\Programs\Inno Setup 7\ISCC.exe"
call :cari "%ProgramFiles%\Inno Setup 7\ISCC.exe"
call :cari "%ProgramFiles(x86)%\Inno Setup 7\ISCC.exe"
call :cari "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
call :cari "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
call :cari "%ProgramFiles%\Inno Setup 6\ISCC.exe"
if not defined ISCC goto tanpa_inno

"%ISCC%" "installer\cafetaria.iss"
if errorlevel 1 goto gagal_inno

echo.
echo Selesai: dist\CafetariaQueue-Setup.exe
exit /b 0

:cari
if not defined ISCC if exist "%~1" set "ISCC=%~1"
exit /b 0

:gagal_build
echo.
echo Build gagal. Pastikan project sudah dikonfigurasi dengan perintah cmake -S . -B build
exit /b 1

:tanpa_inno
echo.
echo Inno Setup tidak ditemukan. Pasang dari jrsoftware.org, lalu coba lagi.
exit /b 1

:gagal_inno
echo.
echo Pembuatan installer gagal. Baca pesan error di atas.
exit /b 1
