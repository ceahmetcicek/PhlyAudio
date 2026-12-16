; ============================================================================
;  PhlyAudio — Windows kurulum paketi (Inno Setup 6)
;
;  Derleme:  scripts\make-installer.ps1   (ISCC.exe gerekir, bkz. o betik)
;
;  Ne yapar?
;    - VST3 paketlerini Windows'un STANDART VST3 klasörüne kurar
;      (C:\Program Files\Common Files\VST3): her host oraya bakar.
;    - İsteğe bağlı: standalone uygulamaları Program Files\PhlyAudio'ya kurar.
;    - İsteğe bağlı: Belgeler\PhlyAudio\Presets klasörünü hazırlar (kullanıcı
;      presetleri oraya kaydedilir; görünür ve paylaşılabilir olsun diye).
;    - Kaldırıcı ekler (Ayarlar > Uygulamalar listesinde görünür).
;
;  İmza notu: paket imzasızdır; Windows SmartScreen ilk indirmelerde uyarı
;  gösterir. Sürüm notlarında VirusTotal bağlantısı verilir ve kaynak kod
;  GitHub'dadır (AGPLv3) — kullanıcı isterse kendi derleyebilir.
; ============================================================================

#define AppName     "PhlyAudio"
#define AppVersion  "1.0.0"
#define AppPublisher "PhlyAudio"
#define AppUrl      "https://github.com/ceahmetcicek/PhlyAudio"

[Setup]
AppId={{9C3F2A41-7B6E-4F5A-9E21-PHLYAUDIO001}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputDir=..\dist\installer
OutputBaseFilename=PhlyAudio-{#AppVersion}-Windows
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
PrivilegesRequired=admin
UninstallDisplayName={#AppName} {#AppVersion}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "turkish";  MessagesFile: "compiler:Languages\Turkish.isl"

[Types]
Name: "full";    Description: "Full installation (VST3 + standalone apps)"
Name: "vst3";    Description: "VST3 plug-ins only"
Name: "custom";  Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plug-ins (recommended)"; Types: full vst3 custom; Flags: fixed
Name: "standalone"; Description: "Standalone applications";     Types: full

[Tasks]
; Kullanıcı presetlerinin yaşadığı klasörü hazırla. Varsayılan AÇIK:
; preset kaydetmek isteyen kullanıcı klasörü aramasın.
Name: "presetfolder"; Description: "Create preset folder in Documents (Documents\PhlyAudio\Presets)"; GroupDescription: "Presets:"

[Files]
; --- VST3 paketleri (klasör yapısı; her biri bir .vst3 ''bundle''ı) --------
Source: "..\dist\VST3\*"; DestDir: "{commoncf}\VST3"; Components: vst3; \
    Flags: ignoreversion recursesubdirs createallsubdirs

; --- Standalone uygulamalar ------------------------------------------------
Source: "..\dist\Standalone\*.exe"; DestDir: "{app}"; Components: standalone; \
    Flags: ignoreversion

; --- Belgeler: preset klasörü için kısa açıklama ---------------------------
Source: "PRESETS-README.txt"; DestDir: "{userdocs}\PhlyAudio\Presets"; \
    Tasks: presetfolder; Flags: ignoreversion

[Icons]
Name: "{group}\PhlyAudio on GitHub"; Filename: "{#AppUrl}"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"

[Code]
// v1 öncesi sürümler VST3'leri standart olmayan bir klasöre kuruyordu
// (Program Files\Vstplugins\phly_audio_v1). Orada kopya kalırsa DAW her
// plugin'i İKİ KEZ görür; kurulumdan önce uyarıp temizlemeyi öneriyoruz.
function LegacyFolder(): String;
begin
  Result := ExpandConstant('{commonpf}\Vstplugins\phly_audio_v1');
end;

function InitializeSetup(): Boolean;
begin
  Result := True;

  if DirExists(LegacyFolder()) then
  begin
    if MsgBox('An older PhlyAudio folder was found:' + #13#10 + LegacyFolder() + #13#10#13#10 +
              'If it stays, your DAW will list every plug-in twice. Remove it now?',
              mbConfirmation, MB_YESNO) = IDYES then
      DelTree(LegacyFolder(), True, True, True);
  end;
end;
