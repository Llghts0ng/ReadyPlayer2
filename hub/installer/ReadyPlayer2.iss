; Ready Player-2's player package (launcher step L6a; launcher plan, "L6 plan"; DECIDED by the owner, November 26, 2026:
; one Setup.exe made with Inno Setup, for the Windows user only, Start menu and Desktop shortcut).
;
; Built by scripts\build-package.ps1, which gathers the files into Tools\package\app and passes the version:
;   ISCC.exe /DAppVersion=0.6.0 /DStage=<...>\Tools\package\app /DOutDir=<...>\Tools\package hub\installer\ReadyPlayer2.iss
; Installs into %LOCALAPPDATA%\ReadyPlayer2\app without administrator rights. Settings, logs, the sampled cache, Prism's
; data and the Skyrim copy are made later by the launcher, outside this folder, so uninstalling or updating never
; touches them.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef Stage
  #error Pass /DStage=<folder with the gathered files> (scripts\build-package.ps1 does this)
#endif
#ifndef OutDir
  #define OutDir "."
#endif

[Setup]
; A fixed id, so a newer Setup.exe updates the same install (never change it).
AppId={{6E1D2B57-3C4A-4F0E-9A57-52A1D0C0F2B7}
AppName=Ready Player-2
AppVersion={#AppVersion}
AppVerName=Ready Player-2 {#AppVersion}
AppPublisher=Ready Player-2 contributors
AppPublisherURL=https://github.com/Llghts0ng/ReadyPlayer2
DefaultDirName={localappdata}\ReadyPlayer2\app
DisableDirPage=yes
DefaultGroupName=Ready Player-2
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutDir}
OutputBaseFilename=ReadyPlayer2-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=Ready Player-2
UninstallDisplayIcon={app}\ReadyPlayer2.exe
; Setup.exe's own icon: the portal sprite (scripts\make-icon.ps1); the shortcuts take it from ReadyPlayer2.exe.
SetupIconFile=..\ReadyPlayer2.Hub\Assets\portal.ico
; Our licence (GPLv3), shown before installing.
LicenseFile={#Stage}\licenses\ReadyPlayer2-LICENSE.txt
; The launcher must be closed to be updated.
CloseApplications=yes

[Tasks]
Name: "desktopicon"; Description: "Make a Desktop shortcut"; GroupDescription: "Shortcuts:"

[Files]
; Files left from an older version are removed first (the [InstallDelete] below), so nothing stale stays.
Source: "{#Stage}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[InstallDelete]
Type: filesandordirs; Name: "{app}\*"

[Icons]
Name: "{autoprograms}\Ready Player-2"; Filename: "{app}\ReadyPlayer2.exe"
Name: "{autodesktop}\Ready Player-2"; Filename: "{app}\ReadyPlayer2.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\ReadyPlayer2.exe"; Description: "Start Ready Player-2"; Flags: nowait postinstall skipifsilent
; An update started by the launcher (/SILENT /update=yes, hub/ReadyPlayer2.Hub/Updater.cs): start the launcher again.
Filename: "{app}\ReadyPlayer2.exe"; Flags: nowait; Check: IsUpdate

[Code]
function IsUpdate: Boolean;
begin
  Result := ExpandConstant('{param:update|no}') = 'yes';
end;
