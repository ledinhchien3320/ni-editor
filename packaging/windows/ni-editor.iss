; Inno Setup script for NI Editor (Windows installer). Build with:  iscc /DAppVersion=0.1.0 /DSourceDir=<deploy folder> ni-editor.iss
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\deploy"
#endif

[Setup]
AppId={{EFB23D39-33B0-49ED-AC74-23331F6680E1}
AppName=NI Editor
AppVersion={#AppVersion}
AppPublisher=Namitaly Studio
DefaultDirName={autopf}\NI Editor
DefaultGroupName=NI Editor
OutputBaseFilename=NI-Editor-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
PrivilegesRequired=admin
ChangesAssociations=yes
UninstallDisplayIcon={app}\NI Editor.exe
WizardStyle=modern

[Languages]
; Vietnamese is not an official Inno Setup translation, so the wizard uses English; our own strings stay Vietnamese.
Name: "en"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Tạo biểu tượng trên màn hình"; GroupDescription: "Biểu tượng:"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{group}\NI Editor"; Filename: "{app}\NI Editor.exe"
Name: "{group}\Gỡ cài đặt NI Editor"; Filename: "{uninstallexe}"
Name: "{autodesktop}\NI Editor"; Filename: "{app}\NI Editor.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\.nidesign"; ValueType: string; ValueName: ""; ValueData: "NIEditor.Design"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\NIEditor.Design"; ValueType: string; ValueName: ""; ValueData: "Thiết kế NI Editor"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\NIEditor.Design\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\NI Editor.exe"" ""%1"""

[Run]
Filename: "{app}\NI Editor.exe"; Description: "Mở NI Editor"; Flags: nowait postinstall skipifsilent
