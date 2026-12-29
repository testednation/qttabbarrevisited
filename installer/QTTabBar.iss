; QTTabBar Revisited v2.0.0 — Unified Native C++ Inno Setup 6 Installer
; Zero .NET Framework dependencies — installs native x64/x86 QTTabBar.dll, Manager, Plugins & Translations.

#define MyAppName      "QTTabBar Revisited"
#define MyAppVersion   "2.0.0"
#define MyAppPublisher "QTTabBar Revisited Contributors"
#define MyAppURL       "https://github.com/testednation/qttabbarrevisited"
#define MyAppExeName   "QTTabBarManager.exe"

[Setup]
AppId={{D2BF470E-ED1C-487F-A333-2BD8835EB6CE}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
DefaultDirName={autopf}\QTTabBar Revisited
DefaultGroupName={#MyAppName}
LicenseFile=..\LICENSE.txt
SetupIconFile=..\assets\QTTabBar.ico
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible x86compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=QTTabBarRevisited-{#MyAppVersion}-Setup
PrivilegesRequired=admin
WizardStyle=modern

[Files]
; 64-bit native binaries
Source: "..\build\x64\QTTabBar.dll";          DestDir: "{app}"; Check: Is64BitInstallMode; Flags: ignoreversion restartreplace
Source: "..\build\x64\QTTabBarManager.exe";   DestDir: "{app}"; Check: Is64BitInstallMode; Flags: ignoreversion
Source: "..\build\x64\Plugins\*.dll";         DestDir: "{app}\Plugins"; Check: Is64BitInstallMode; Flags: ignoreversion
; 32-bit native binaries
Source: "..\build\x86\QTTabBar.dll";          DestDir: "{app}"; Check: not Is64BitInstallMode; Flags: ignoreversion restartreplace
Source: "..\build\x86\QTTabBarManager.exe";   DestDir: "{app}"; Check: not Is64BitInstallMode; Flags: ignoreversion
Source: "..\build\x86\Plugins\*.dll";         DestDir: "{app}\Plugins"; Check: not Is64BitInstallMode; Flags: ignoreversion
; Language packs & docs
Source: "..\Translations\*.xml";              DestDir: "{app}\Translations"; Flags: ignoreversion
Source: "..\LICENSE.txt";                     DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md";                       DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\QTTabBar Options";      Filename: "{app}\{#MyAppExeName}"; Parameters: "--options"
Name: "{group}\QTTabBar Workbench";    Filename: "{app}\{#MyAppExeName}"
Name: "{group}\File Hash Computer";    Filename: "{app}\{#MyAppExeName}"; Parameters: "--hash"
Name: "{group}\Uninstall {#MyAppName}";Filename: "{uninstallexe}"

[Run]
Filename: "{sys}\regsvr32.exe"; Parameters: "/s ""{app}\QTTabBar.dll"""; StatusMsg: "Registering QTTabBar Native COM Shell Extension..."; Flags: runhidden
Filename: "{app}\{#MyAppExeName}"; Parameters: "--options"; Description: "Open QTTabBar Options"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{sys}\regsvr32.exe"; Parameters: "/u /s ""{app}\QTTabBar.dll"""; RunOnceId: "UnregisterQTTabBarCOM"; Flags: runhidden
