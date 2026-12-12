; SPACE REVERB – instalator Windows x64 (Inno Setup 6).
; Budowany w CI (.github/workflows/ci.yml, krok "Instalator"). Lokalnie:
;   "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DAppVersion=0.2.0 /DBuildDir=..\build\windows-x64 installer\space_reverb.iss
; Wszystkie teksty po polsku (Languages\Polish.isl z Inno Setup + własne komunikaty niżej).
; Plik zapisany jako UTF-8 z BOM: bez BOM Inno Setup zepsuje polskie znaki.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\build\windows-x64"
#endif
#ifndef ManualHtml
  #define ManualHtml "..\build\manual\instrukcja.html"
#endif
#define RepoDir ".."
#define PluginOut BuildDir + "\products\space_reverb\SpaceReverb_artefacts\Release"
#define AppName "SPACE REVERB"

[Setup]
; Stały identyfikator: nowe wersje aktualizują poprzednią instalację. NIE ZMIENIAĆ.
AppId={{6F1C2B7E-3D44-4B8A-9C21-5A0E7D9F4B13}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=SPACE
DefaultDirName={autopf}\SPACE\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
OutputDir={#RepoDir}\build\installer
OutputBaseFilename=SPACE-REVERB-{#AppVersion}-Windows-x64-instalator
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#AppName} {#AppVersion}
UninstallDisplayIcon={app}\{#AppName}.exe
CloseApplications=yes
SetupLogging=yes

[Languages]
Name: "pl"; MessagesFile: "compiler:Languages\Polish.isl"

[CustomMessages]
pl.CompVst3=Wtyczka VST3 (do programów DAW)
pl.CompStandalone=Program samodzielny (Standalone)
pl.CompLibrary=Biblioteka: materiały, ośrodki, presety i przykładowe sceny
pl.CompDocs=Instrukcja użytkownika (po polsku)
pl.CompTools=Narzędzie wiersza poleceń spacecli (dla zaawansowanych)
pl.TaskDesktop=Utwórz ikonę programu na pulpicie
pl.GroupManual=Instrukcja SPACE REVERB
pl.GroupLibrary=Biblioteka SPACE REVERB
pl.GroupUninstall=Odinstaluj SPACE REVERB
pl.RunStandalone=Uruchom SPACE REVERB (program samodzielny)
pl.RunManual=Otwórz instrukcję użytkownika

[Types]
Name: "full"; Description: "Pełna instalacja"
Name: "custom"; Description: "Instalacja niestandardowa"; Flags: iscustom

[Components]
Name: "vst3"; Description: "{cm:CompVst3}"; Types: full custom
Name: "standalone"; Description: "{cm:CompStandalone}"; Types: full custom
Name: "library"; Description: "{cm:CompLibrary}"; Types: full custom
Name: "docs"; Description: "{cm:CompDocs}"; Types: full custom
Name: "tools"; Description: "{cm:CompTools}"; Types: full

[Tasks]
Name: "desktopicon"; Description: "{cm:TaskDesktop}"; Components: standalone; Flags: unchecked

[Files]
; VST3: standardowe miejsce wtyczek VST3 w Windows, C:\Program Files\Common Files\VST3
Source: "{#PluginOut}\VST3\{#AppName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
; Program samodzielny
Source: "{#PluginOut}\Standalone\{#AppName}.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
; Biblioteka (dane czytelne dla człowieka; wtyczka ma też ich wbudowaną kopię). Katalogi dodane
; przez kolejne etapy (np. data\presets, data\media) trafią tu same, bez zmiany tego pliku.
Source: "{#RepoDir}\data\*"; DestDir: "{commonappdata}\SPACE\{#AppName}\Biblioteka"; Components: library; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoDir}\examples\scenes\*.json"; DestDir: "{commonappdata}\SPACE\{#AppName}\Biblioteka\sceny"; Components: library; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#RepoDir}\docs\materials.md"; DestDir: "{commonappdata}\SPACE\{#AppName}\Biblioteka"; DestName: "materialy.md"; Components: library; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#RepoDir}\docs\medium-model.md"; DestDir: "{commonappdata}\SPACE\{#AppName}\Biblioteka"; DestName: "osrodki.md"; Components: library; Flags: ignoreversion skipifsourcedoesntexist
; Instrukcja (jeden plik HTML z wbudowanymi ilustracjami, zbudowany przez tools/docs/build_manual.py)
Source: "{#ManualHtml}"; DestDir: "{app}"; DestName: "Instrukcja SPACE REVERB.html"; Components: docs; Flags: ignoreversion
; Narzędzie wiersza poleceń
Source: "{#BuildDir}\tools\spacecli\Release\spacecli.exe"; DestDir: "{app}\narzedzia"; Components: tools; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Components: standalone
Name: "{group}\{cm:GroupManual}"; Filename: "{app}\Instrukcja SPACE REVERB.html"; Components: docs
Name: "{group}\{cm:GroupLibrary}"; Filename: "{commonappdata}\SPACE\{#AppName}\Biblioteka"; Components: library
Name: "{group}\{cm:GroupUninstall}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppName}.exe"; Description: "{cm:RunStandalone}"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked
Filename: "{app}\Instrukcja SPACE REVERB.html"; Description: "{cm:RunManual}"; Components: docs; Flags: shellexec nowait postinstall skipifsilent

[UninstallDelete]
; Usuń pozostałości po wtyczce i bibliotece (ustawienia użytkownika w %APPDATA% zostają).
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
Type: filesandordirs; Name: "{commonappdata}\SPACE\{#AppName}"
Type: dirifempty; Name: "{commonappdata}\SPACE"
Type: dirifempty; Name: "{app}"
Type: dirifempty; Name: "{autopf}\SPACE"
