#ifndef PayloadDir
 #error PayloadDir must name the prepared r43 portable folder
#endif
#ifndef OutputDir
 #define OutputDir "..\dist"
#endif
#ifndef AppRevision
 #define AppRevision "43"
#endif
#ifdef TestInstaller
 #define AppIdentity "IENative-Installer-Test"
 #define OutputName "IENative-Setup-Test-r" + AppRevision
#else
 #define AppIdentity "{{C5567AB2-89CD-48FA-8851-51EAE885A140}"
 #define OutputName "IENative-Setup-r" + AppRevision
#endif
[Setup]
AppId={#AppIdentity}
AppName=IE Native
AppVersion={#AppRevision}.0
AppVerName=IE Native r{#AppRevision}
AppPublisher=twisty-nado
AppPublisherURL=https://github.com/twisty-nado/ie-native
AppUpdatesURL=https://github.com/twisty-nado/ie-native/releases
DefaultDirName={localappdata}\Programs\IENative
DefaultGroupName=IE Native
PrivilegesRequired=lowest
MinVersion=6.0sp2
ArchitecturesAllowed=x86 x64
OutputDir={#OutputDir}
OutputBaseFilename={#OutputName}
SetupIconFile=..\assets\ie.ico
UninstallDisplayIcon={app}\versions\r{#AppRevision}\IENative.exe
VersionInfoVersion={#AppRevision}.0.0.0
Compression=lzma2
SolidCompression=yes
WizardStyle=classic
CloseApplications=no
RestartApplications=no
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
UninstallFilesDir={app}\uninstall
[Tasks]
Name: desktopicon; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked
[Files]
Source: "{#PayloadDir}\*"; DestDir: "{app}\versions\r{#AppRevision}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Icons]
Name: "{userprograms}\IE Native\IE Native"; Filename: "{app}\versions\r{#AppRevision}\IENative.exe"; WorkingDir: "{app}\versions\r{#AppRevision}"
Name: "{userdesktop}\IE Native"; Filename: "{app}\versions\r{#AppRevision}\IENative.exe"; WorkingDir: "{app}\versions\r{#AppRevision}"; Tasks: desktopicon
Name: "{userprograms}\IE Native\IE Native (previous version)"; Filename: "{code:PreviousLauncher}"; WorkingDir: "{code:PreviousFolder}"; Check: HavePrevious
[Run]
Filename: "{app}\versions\r{#AppRevision}\IENative.exe"; Description: "Open IE Native"; Flags: nowait postinstall skipifsilent
[Code]
var Previous: String;
function ValidRevision(Value: String): Boolean;
var I: Integer;
begin
 Result := (Length(Value) >= 2) and (Length(Value) <= 10);
 if not Result then exit;
 Result := Value[1] = 'r';
 for I := 2 to Length(Value) do
  if (Value[I] < '0') or (Value[I] > '9') then Result := False;
end;
function PreviousFolder(Param: String): String;
begin
 Result := ExpandConstant('{app}\versions\') + Previous;
end;
function PreviousLauncher(Param: String): String;
begin
 Result := PreviousFolder('') + '\IENative.exe';
end;
function HavePrevious(): Boolean;
begin
 Result := ValidRevision(Previous) and (Previous <> 'r{#AppRevision}') and FileExists(PreviousLauncher(''));
end;
procedure CurStepChanged(CurStep: TSetupStep);
begin
 if CurStep = ssInstall then
  Previous := GetIniString('Install', 'CurrentVersion', '', ExpandConstant('{app}\installation.ini'));
 if CurStep = ssPostInstall then begin
  if HavePrevious() then
   SetIniString('Install', 'PreviousVersion', Previous, ExpandConstant('{app}\installation.ini'));
  SetIniString('Install', 'CurrentVersion', 'r{#AppRevision}', ExpandConstant('{app}\installation.ini'));
 end;
end;
