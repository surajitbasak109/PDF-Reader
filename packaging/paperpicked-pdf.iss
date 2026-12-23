#define AppName "Paperpicked PDF"
#define AppVersion "0.1.0"
#define AppPublisher "Paperpicked PDF"
#define AppExeName "pdf-reader.exe"

[Setup]
AppId={{4B5198D5-03B7-4A8A-A4EE-AF0BE7BA6C2C}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\Paperpicked PDF
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
OutputDir=..\build-paperpicked-debug\installer
OutputBaseFilename=Paperpicked-PDF-Setup-{#AppVersion}-x64
ArchitecturesInstallIn64BitMode=x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\{#AppExeName}
SetupIconFile=..\assets\pdf-reader.ico

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked

[Files]
Source: "..\build-paperpicked-debug\portable\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExeName}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExeName}"; Description: "Launch {#AppName}"; Flags: postinstall nowait skipifsilent
