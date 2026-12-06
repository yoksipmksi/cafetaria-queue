; Skrip Inno Setup untuk "Antrean Kafetaria Kampus".
; Cocok untuk Inno Setup 6.3 ke atas dan Inno Setup 7.
; Cara memakai: lihat README.md bagian "Membuat installer (Windows)".
;
; Bangun dulu versi Release:  cmake --build build --config Release
; Lalu klik dua kali installer\build-installer.bat
; atau buka file ini di Inno Setup dan tekan Compile (Ctrl+F9).

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif

; Lokasi hasil build. Visual Studio memakai ..\build\Release,
; generator lain (NMake/Ninja) memakai ..\build
; Bisa diganti dari command line: ISCC /DBuildDir=..\build cafetaria.iss
#ifndef BuildDir
  #define BuildDir "..\build\Release"
#endif

; Versi minor Visual C++ Runtime (14.x) yang dibutuhkan program hasil build Anda.
; 50 = Visual Studio 2026 (14.50). Jika membangun dengan Visual Studio 2022, ganti ke 38.
#ifndef MinVCMinor
  #define MinVCMinor 50
#endif

#define AppName    "Sistem Antrean Cafetaria Kampus"
#define AppExeName "surat-undangan-nikah.pdf.exe"
#define DataFolder "CafetariaQueue"

[Setup]
; AppId dibuat sekali dan JANGAN diganti. ID yang sama membuat versi baru
; terpasang menimpa versi lama (upgrade), bukan menjadi aplikasi kedua.
AppId={{54D12471-63B1-463A-A2EA-1B80319E743E}
AppName={#AppName}
AppVersion={#AppVersion}
DefaultDirName={autopf}\CafetariaQueue
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
; Pasang per-pengguna: tidak perlu hak admin, dan nanti pembaruan juga tidak perlu.
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=CafetariaQueue-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\{#AppExeName}
; Tutup aplikasi yang sedang berjalan saat memasang versi baru.
CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
; Terjemahan Indonesia tidak ikut bawaan Inno Setup. Jika ingin wizard berbahasa
; Indonesia, unduh Indonesian.isl dari halaman terjemahan tidak resmi di
; jrsoftware.org, taruh di folder Languages milik Inno Setup, lalu aktifkan:
; Name: "indonesian"; MessagesFile: "compiler:Languages\Indonesian.isl"

[Tasks]
Name: "desktopicon"; Description: "Buat shortcut di Desktop"; GroupDescription: "Shortcut:"; Flags: unchecked

[Files]
Source: "{#BuildDir}\{#AppExeName}"; DestDir: "{app}"; Flags: ignoreversion
; File .dll lain di folder build (jika ada)
Source: "{#BuildDir}\*.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
; Folder tampilan HTML/CSS/JS
Source: "..\ui\*"; DestDir: "{app}\ui"; Flags: ignoreversion recursesubdirs createallsubdirs
#if FileExists(SourcePath + "redist\vc_redist.x64.exe")
; Opsional: ikut dibawa jika file ini ada di installer\redist
Source: "redist\vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall
#endif

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
#if FileExists(SourcePath + "redist\vc_redist.x64.exe")
; shellexec agar Windows bisa meminta izin admin (UAC) khusus untuk langkah ini
; Hanya dijalankan jika runtime di komputer ini belum ada atau terlalu lama. Menjalankannya
; saat tidak perlu membuat Windows meminta restart (lihat RestartIfNeededByRun di dokumentasi Inno Setup).
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Memasang Visual C++ Runtime..."; Flags: shellexec waituntilterminated; Check: VCRedistDibutuhkan
#endif
; Setelah pembaruan otomatis (installer dijalankan aplikasi dengan /UPDATE=1),
; buka lagi aplikasinya. Entri postinstall di bawah dilewati pada mode senyap.
Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"; Flags: nowait; Check: SedangUpdate
Filename: "{app}\{#AppExeName}"; Description: "Jalankan {#AppName}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent
Filename: "https://developer.microsoft.com/microsoft-edge/webview2/"; Description: "Buka halaman unduh WebView2 Runtime"; Flags: postinstall shellexec skipifsilent; Check: not WebView2Installed

[Code]
const
  WebView2Guid = '{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';

function VersiTerdaftar(Root: Integer; const Path: String): Boolean;
var
  Versi: String;
begin
  Result := RegQueryStringValue(Root, Path, 'pv', Versi)
            and (Versi <> '') and (Versi <> '0.0.0.0');
end;

function WebView2Installed(): Boolean;
begin
  Result :=
    VersiTerdaftar(HKLM, 'SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\' + WebView2Guid) or
    VersiTerdaftar(HKLM, 'SOFTWARE\Microsoft\EdgeUpdate\Clients\' + WebView2Guid) or
    VersiTerdaftar(HKCU, 'Software\Microsoft\EdgeUpdate\Clients\' + WebView2Guid);
end;

// True jika Visual C++ Runtime x64 belum terpasang atau versinya lebih rendah dari MinVCMinor.
function VCRedistDibutuhkan(): Boolean;
var
  Mayor, Minor: Cardinal;
begin
  Result := True;
  if RegQueryDWordValue(HKLM, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Major', Mayor) and
     RegQueryDWordValue(HKLM, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Minor', Minor) then
    Result := not ((Mayor > 14) or ((Mayor = 14) and (Minor >= {#MinVCMinor})));
end;

// True jika installer dijalankan oleh fitur pembaruan otomatis (parameter /UPDATE=1).
function SedangUpdate(): Boolean;
begin
  Result := ExpandConstant('{param:UPDATE|0}') = '1';
end;

function InitializeSetup(): Boolean;
begin
  Result := True;
  // Instalasi senyap (/SILENT) tidak menampilkan pertanyaan apa pun.
  if (not WizardSilent) and (not WebView2Installed()) then
    Result := MsgBox(
      'WebView2 Runtime belum terpasang di komputer ini.' + #13#10 + #13#10 +
      'Aplikasi memerlukannya untuk menampilkan jendela kasir. ' +
      'Windows 10 dan 11 biasanya sudah memilikinya. ' +
      'Anda bisa memasangnya setelah instalasi selesai.' + #13#10 + #13#10 +
      'Lanjutkan instalasi?',
      mbConfirmation, MB_YESNO) = IDYES;
end;

// Saat uninstall, data antrean TIDAK dihapus kecuali pengguna memilih.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Data: String;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    Data := ExpandConstant('{userappdata}\{#DataFolder}');
    if (not UninstallSilent) and DirExists(Data) then
      if MsgBox('Hapus juga data antrean dan riwayat pesanan?' + #13#10 + #13#10 + Data,
                mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        DelTree(Data, True, True, True);
  end;
end;
