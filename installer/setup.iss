; RestMoment Inno Setup - builds dist\RestMoment-Setup.exe
; 本脚本位于 installer\，路径相对脚本目录

#define MyAppName "RestMoment"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "RestMoment"
#define MyAppExeName "RestMoment.exe"
#define MyAppId "{{A8F3C2E1-9B4D-4F6A-8E2C-1D0B7A5C3F91}"

[Setup]
AppId={#MyAppId}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={localappdata}\Programs\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=..\dist
OutputBaseFilename=RestMoment-Setup
SetupIconFile=..\Assets\app.ico
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\{#MyAppExeName}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=yes
CloseApplicationsFilter=RestMoment.exe

[Languages]
Name: "chinesesimplified"; MessagesFile: "Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "附加选项:"; Flags: unchecked
Name: "autostart"; Description: "开机时自动启动"; GroupDescription: "附加选项:"

[Files]
Source: "..\publish\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\卸载 {#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--uninstall"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "RestMoment"; ValueData: """{app}\{#MyAppExeName}"" --minimized"; Flags: uninsdeletevalue; Tasks: autostart

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "立即运行 RestMoment"; Flags: nowait postinstall skipifsilent

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
var
  UninstallKey: String;
  UninstallCmd: String;
begin
  if CurStep = ssPostInstall then
  begin
    UninstallKey := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{A8F3C2E1-9B4D-4F6A-8E2C-1D0B7A5C3F91}_is1';
    UninstallCmd := '"' + ExpandConstant('{app}\{#MyAppExeName}') + '" --uninstall';
    RegWriteStringValue(HKEY_CURRENT_USER, UninstallKey, 'UninstallString', UninstallCmd);
    RegWriteStringValue(HKEY_CURRENT_USER, UninstallKey, 'QuietUninstallString',
      '"' + ExpandConstant('{uninstallexe}') + '" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART');
  end;
end;

function InitializeUninstall(): Boolean;
var
  ResultCode: Integer;
  AppExe: String;
begin
  if UninstallSilent then
  begin
    Result := True;
    Exit;
  end;

  AppExe := ExpandConstant('{app}\{#MyAppExeName}');
  if FileExists(AppExe) then
  begin
    Exec(AppExe, '--uninstall', ExpandConstant('{app}'), SW_SHOWNORMAL, ewWaitUntilTerminated, ResultCode);
    Result := False;
    Exit;
  end;

  Result := MsgBox('确定卸载 RestMoment 吗？', mbConfirmation, MB_YESNO) = IDYES;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    RegDeleteValue(HKEY_CURRENT_USER,
      'Software\Microsoft\Windows\CurrentVersion\Run', 'RestMoment');
  end;
end;
