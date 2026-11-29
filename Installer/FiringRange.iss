; Firing Range - Windows installer.
;
; Turns the staged Shipping build in Packaged\Windows into a single
; Setup.exe. The player runs it, clicks through the wizard and gets the
; game in Program Files with a Start menu entry and an uninstall entry.
; No engine, no launcher, no archive to unpack by hand.
;
; Build it with:  fr installer
; Inno Setup:     https://jrsoftware.org/isdl.php
;
; The file is plain ASCII on purpose: the wizard takes its Russian text
; from Russian.isl, so nothing written here needs letters outside English.

#define AppName       "Firing Range"
#define AppVersion    "1.0.0"
#define AppPublisher  "zutemiss, dshadykh"
#define AppUrl        "https://github.com/UZhomart/firing-range"
#define GameExe       "FiringRange.exe"

; 'fr installer' passes these in. The defaults keep the script usable by
; hand from inside the Installer folder.
#ifndef StageDir
  #define StageDir "..\Packaged\Windows"
#endif
#ifndef OutDir
  #define OutDir "..\Packaged"
#endif

[Setup]
AppId={{C3C27049-6705-4B30-A0B8-293505060B2D}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}
VersionInfoVersion={#AppVersion}
VersionInfoCompany={#AppPublisher}
DefaultDirName={autopf}\FiringRange
DefaultGroupName={#AppName}
AllowNoIcons=yes
OutputDir={#OutDir}
OutputBaseFilename=FiringRange-Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
; A player without administrator rights can still install the game into
; their own profile: the wizard asks which of the two to do.
PrivilegesRequiredOverridesAllowed=dialog commandline
UninstallDisplayIcon={app}\{#GameExe}
UninstallDisplayName={#AppName}

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
; Debug symbols and the staging manifests are left out, the same way
; 'fr package' leaves them out of the zip: the game does not read them and
; they are a third of the build.
Source: "{#StageDir}\*"; DestDir: "{app}"; \
    Excludes: "*.pdb,*.debug,*.sym,Manifest_*"; \
    Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#GameExe}"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#GameExe}"; Tasks: desktopicon

[Run]
; The Microsoft runtime libraries the engine links against, installed
; only where they are missing: that spares most players the second
; prompt for administrator rights.
Filename: "{app}\Engine\Extras\Redist\en-us\UEPrereqSetup_x64.exe"; \
    Parameters: "/quiet /norestart"; \
    StatusMsg: "Installing the Microsoft runtime libraries..."; \
    Check: NeedsRuntime; \
    Flags: waituntilterminated skipifdoesntexist
Filename: "{app}\{#GameExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; \
    Flags: nowait postinstall skipifsilent

[Code]

// The runtime libraries register this key when they install. Reading it
// keeps the bundle from running on a machine that already has them.
function NeedsRuntime: Boolean;
begin
  Result := not RegKeyExists(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64');
end;
