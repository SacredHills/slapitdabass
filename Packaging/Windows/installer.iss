; Build: iscc /DAppVersion=x.y.z /DArtefacts=<...\SlapItDaBass_artefacts\Release> installer.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef Artefacts
  #define Artefacts "..\..\build\SlapItDaBass_artefacts\Release"
#endif

[Setup]
AppId={{6B6B0A5E-7C1F-4D43-9B1D-5E0C2A9F4D31}
AppName=Slap It Da Bass
AppVersion={#AppVersion}
AppPublisher=Sacred Hills Studio
VersionInfoVersion={#AppVersion}
DefaultDirName={autopf}\SacredHills\Slap It Da Bass
DefaultGroupName=Slap It Da Bass
LicenseFile=..\..\LICENSE
SetupIconFile=..\..\Assets\Icons\icon.ico
UninstallDisplayIcon={app}\Slap It Da Bass.exe
OutputDir=..\..\dist
OutputBaseFilename=SlapItDaBass-{#AppVersion}-Windows-x64-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Types]
Name: "full"; Description: "VST3 plugin and standalone application"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin (64-bit)"; Types: full custom
Name: "app"; Description: "Standalone application"; Types: full custom

[Files]
Source: "{#Artefacts}\VST3\Slap It Da Bass.vst3\*"; DestDir: "{code:Vst3Dir}\Slap It Da Bass.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs; Components: vst3
Source: "{#Artefacts}\Standalone\Slap It Da Bass.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"
Source: "..\..\THIRD_PARTY.md"; DestDir: "{app}"
Source: "..\..\CHANGELOG.md"; DestDir: "{app}"
Source: "..\..\Documentation\UserManual.md"; DestDir: "{app}\Documentation"
Source: "..\..\Documentation\Installation.md"; DestDir: "{app}\Documentation"

[Icons]
Name: "{group}\Slap It Da Bass"; Filename: "{app}\Slap It Da Bass.exe"; Components: app
Name: "{group}\Uninstall Slap It Da Bass"; Filename: "{uninstallexe}"

; User presets live in %APPDATA%\SacredHills\SlapItDaBass and are deliberately never touched.

[Code]
var
  Vst3Page: TInputDirWizardPage;

procedure InitializeWizard;
begin
  Vst3Page := CreateInputDirPage(wpSelectComponents, 'VST3 folder', 'Where should the VST3 plugin be installed?',
    'The standard folder is recommended; most hosts scan it automatically.', False, '');
  Vst3Page.Add('');
  Vst3Page.Values[0] := GetPreviousData('Vst3Dir', ExpandConstant('{commoncf64}\VST3'));
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'Vst3Dir', Vst3Page.Values[0]);
end;

function Vst3Dir(Param: String): String;
begin
  Result := Vst3Page.Values[0];
end;
