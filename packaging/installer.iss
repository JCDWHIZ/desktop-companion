; Built by scripts/package.ps1, which passes AppVersion, StageDir and OutputDir.
#define AppName "Desktop Companion"
#define AppExe "DesktopCompanion.exe"
#define AppUrl "https://github.com/JCDWHIZ/Desktop-companion"

[Setup]
; Never change the id: Windows recognises an existing installation by it.
AppId={{6B0B3C0E-6D0B-4B57-9C39-2B5E0F6C7A41}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=JCDWHIZ
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
VersionInfoVersion={#AppVersion}
; For the current user only, so no administrator password is needed.
PrivilegesRequired=lowest
DefaultDirName={autopf}\{#AppName}
DisableProgramGroupPage=yes
DisableDirPage=auto
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir={#OutputDir}
OutputBaseFilename=DesktopCompanion-{#AppVersion}-setup
SetupIconFile=companion.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
WizardStyle=modern
Compression=lzma2
SolidCompression=yes

[Tasks]
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Registry]
; Written by the companion itself when starting with Windows is turned on.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "DesktopCompanion"; Flags: uninsdeletevalue dontcreatekey
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run"; ValueType: none; ValueName: "DesktopCompanion"; Flags: uninsdeletevalue dontcreatekey

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[Code]
procedure EndCompanion;
var
  Code: Integer;
begin
  if FileExists(ExpandConstant('{app}\{#AppExe}')) then
    Exec(ExpandConstant('{app}\{#AppExe}'), '--quit', '', SW_HIDE, ewWaitUntilTerminated, Code);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  EndCompanion;
  Result := '';
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Code: Integer;
begin
  if CurUninstallStep = usUninstall then
    EndCompanion;
  if (CurUninstallStep = usPostUninstall)
    and (SuppressibleMsgBox('Do you also want to delete your settings, the diagnostic log, and what he remembers about you?',
                            mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES) then
  begin
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\JCDWHIZ\DesktopCompanion');
    RegDeleteKeyIfEmpty(HKCU, 'Software\JCDWHIZ');
    DelTree(ExpandConstant('{localappdata}\JCDWHIZ\DesktopCompanion'), True, True, True);
    RemoveDir(ExpandConstant('{localappdata}\JCDWHIZ'));
    { API keys of the optional assistant. }
    Exec(ExpandConstant('{sys}\cmdkey.exe'), '/delete:JCDWHIZ/DesktopCompanion/anthropic', '', SW_HIDE, ewWaitUntilTerminated, Code);
    Exec(ExpandConstant('{sys}\cmdkey.exe'), '/delete:JCDWHIZ/DesktopCompanion/openai', '', SW_HIDE, ewWaitUntilTerminated, Code);
    Exec(ExpandConstant('{sys}\cmdkey.exe'), '/delete:JCDWHIZ/DesktopCompanion/gemini', '', SW_HIDE, ewWaitUntilTerminated, Code);
    Exec(ExpandConstant('{sys}\cmdkey.exe'), '/delete:JCDWHIZ/DesktopCompanion/nvidia', '', SW_HIDE, ewWaitUntilTerminated, Code);
    Exec(ExpandConstant('{sys}\cmdkey.exe'), '/delete:JCDWHIZ/DesktopCompanion/deepseek', '', SW_HIDE, ewWaitUntilTerminated, Code);
    Exec(ExpandConstant('{sys}\cmdkey.exe'), '/delete:JCDWHIZ/DesktopCompanion/custom', '', SW_HIDE, ewWaitUntilTerminated, Code);
  end;
end;
