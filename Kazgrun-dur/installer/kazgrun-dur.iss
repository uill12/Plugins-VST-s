; Inno Setup script: installs the Kazgrun-dur VST3 into the standard
; Windows VST3 folder and the standalone app into Program Files.
#define AppVersion "0.4.0"

[Setup]
AppName=Kazgrun-dur
AppVersion={#AppVersion}
AppPublisher=Kazgrun-dur
DefaultDirName={autopf}\Kazgrun-dur
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
OutputBaseFilename=Kazgrun-dur-{#AppVersion}-setup
Compression=lzma2
SolidCompression=yes
SetupIconFile=kazgrun-dur.ico
UninstallDisplayIcon={app}\kazgrun-dur.ico

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"

[Files]
Source: "..\build\KazgrunDur_artefacts\Release\VST3\Kazgrun-dur.vst3\*"; DestDir: "{commoncf64}\VST3\Kazgrun-dur.vst3"; Flags: recursesubdirs ignoreversion
Source: "..\build\KazgrunDur_artefacts\Release\Standalone\Kazgrun-dur.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "kazgrun-dur.ico"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
; the shortcuts point at the icon file too, so they show it even where the exe icon is cached
Name: "{autoprograms}\Kazgrun-dur"; Filename: "{app}\Kazgrun-dur.exe"; IconFilename: "{app}\kazgrun-dur.ico"
Name: "{autodesktop}\Kazgrun-dur"; Filename: "{app}\Kazgrun-dur.exe"; IconFilename: "{app}\kazgrun-dur.ico"; Tasks: desktopicon

[Run]
; refresh the Windows icon cache so an earlier install's icon does not linger
Filename: "{sys}\ie4uinit.exe"; Parameters: "-show"; Flags: runhidden skipifdoesntexist
Filename: "{app}\Kazgrun-dur.exe"; Description: "Start Kazgrun-dur"; Flags: nowait postinstall skipifsilent
