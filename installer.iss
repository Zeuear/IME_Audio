[Setup]
AppName=ImeAudio (语音输入助手)
AppVersion=1.0.1
DefaultDirName={userpf}\IME Audio
DefaultGroupName=IME Audio
OutputDir=dist\Installer
OutputBaseFilename=ImeAudio_Setup
SetupIconFile=resources\app_icon.ico
UninstallDisplayIcon={app}\ImeAudio.exe
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "startup"; Description: "开机自动启动 (Run at Startup)"; GroupDescription: "系统选项:"

[Files]
Source: "stage\ImeAudio\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[InstallDelete]
; 覆盖安装旧版时清掉已搬进 plugins/ 或不再部署的内容，避免目录里残留两份
Type: filesandordirs; Name: "{app}\platforms"
Type: filesandordirs; Name: "{app}\styles"
Type: filesandordirs; Name: "{app}\tls"
Type: filesandordirs; Name: "{app}\imageformats"
Type: filesandordirs; Name: "{app}\iconengines"
Type: filesandordirs; Name: "{app}\generic"
Type: filesandordirs; Name: "{app}\multimedia"
Type: filesandordirs; Name: "{app}\networkinformation"
Type: filesandordirs; Name: "{app}\translations"
Type: filesandordirs; Name: "{app}\qml"
Type: filesandordirs; Name: "{app}\qmltooling"
Type: files; Name: "{app}\opengl32sw.dll"
Type: files; Name: "{app}\dxcompiler.dll"
Type: files; Name: "{app}\dxil.dll"
Type: files; Name: "{app}\D3Dcompiler_47.dll"
Type: files; Name: "{app}\vc_redist.x64.exe"

[Icons]
Name: "{group}\Voice IME"; Filename: "{app}\ImeAudio.exe"
Name: "{autodesktop}\Voice IME"; Filename: "{app}\ImeAudio.exe"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "SOFTWARE\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "ImeAudio"; ValueData: """{app}\ImeAudio.exe"""; Tasks: startup

[Run]
Filename: "{app}\ImeAudio.exe"; Description: "{cm:LaunchProgram,Voice IME}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}"
