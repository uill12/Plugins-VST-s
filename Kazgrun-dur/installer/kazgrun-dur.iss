; Inno Setup script: installs the Kazgrun-dur VST3 into the standard
; Windows VST3 folder and the standalone app into Program Files.
#define AppVersion "0.1.0"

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

[Files]
Source: "..\build\KazgrunDur_artefacts\Release\VST3\Kazgrun-dur.vst3\*"; DestDir: "{commoncf64}\VST3\Kazgrun-dur.vst3"; Flags: recursesubdirs ignoreversion
Source: "..\build\KazgrunDur_artefacts\Release\Standalone\Kazgrun-dur.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Kazgrun-dur"; Filename: "{app}\Kazgrun-dur.exe"
