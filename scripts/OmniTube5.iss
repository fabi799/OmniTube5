; OmniTube 5 — Inno Setup 6 Per-User Windows x64 Installer Script
; Version synchronized from VERSION via /DAppVersion=<version>
; Strictly preserves {localappdata}\OmniTube5 user data on upgrade and uninstall (§22, §27.9).

#ifndef AppVersion
  #define AppVersion "0.6.0"
#endif
#ifndef StageDir
  #define StageDir "..\dist\staging\installer"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist\development"
#endif

[Setup]
AppId={{8F6C4B91-3A5E-4C17-B5F2-9D6E2A1C7E55}
AppName=OmniTube 5
AppVersion={#AppVersion}
AppPublisher=OmniTube 5 Project
DefaultDirName={localappdata}\Programs\OmniTube5
DefaultGroupName=OmniTube 5
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename=OmniTube5-{#AppVersion}-win-x64-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
DisableProgramGroupPage=yes
SetupIconFile=..\assets\omnitube5.ico
UninstallDisplayIcon={app}\OmniTube5.exe

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "Crear acceso directo en el Escritorio"; GroupDescription: "Accesos directos:"; Flags: unchecked

[InstallDelete]
Type: files; Name: "{app}\omnitabs_assets\vendor\soundfont\MS_Basic.sf3"
Type: files; Name: "{app}\omnitabs_assets\vendor\soundfont\MS_Basic_License.md"
Type: files; Name: "{app}\omnitabs_assets\vendor\soundfont\FluidR3Mono_GM.sf3"
Type: files; Name: "{app}\omnitabs_assets\vendor\soundfont\FluidR3Mono_License.md"
Type: files; Name: "{app}\omnitabs_assets\vendor\soundfont\sonivox.sf2"
Type: files; Name: "{app}\omnitabs_assets\vendor\soundfont\LICENSE"

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\OmniTube 5"; Filename: "{app}\OmniTube5.exe"
Name: "{autodesktop}\OmniTube 5"; Filename: "{app}\OmniTube5.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\OmniTube5.exe"; Description: "Iniciar OmniTube 5"; Flags: nowait postinstall skipifsilent
