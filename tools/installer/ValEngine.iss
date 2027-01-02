; The installer: the package of tools/dev.ps1, plus the drills, the key and the mappings. Made by .github/workflows/release.yml.
;   ISCC /DVersao=1.17.00 /DPacote=<the ValEngine folder, ready> /O<output> tools\installer\ValEngine.iss
[Setup]
AppId={{7B0E5C52-3D0B-4D0E-9C6E-5B1E6A7C2F11}
AppName=ClaysValEngine
AppVersion={#Versao}
AppPublisher=clayprod
AppPublisherURL=https://github.com/clayprod/ClaysValEngine
DefaultDirName={localappdata}\ValEngine
DisableProgramGroupPage=yes
DisableDirPage=no
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
ExtraDiskSpaceRequired=10737418240
LicenseFile={#Pacote}\LICENSE
SetupIconFile=..\..\assets\logo.ico
UninstallDisplayIcon={app}\ValEngine.exe
OutputBaseFilename=ClaysValEngine-Installer
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"

[Messages]
WelcomeLabel2=This will install [name/ver] on your computer.%n%nVALORANT has to be installed: the first time, ClaysValEngine reads the maps, the weapons and the sounds from it. That takes a few minutes and about 10 GB in the folder you choose.%n%nClose VALORANT before you open ClaysValEngine.

[InstallDelete]
; the shortcuts with the name it had before
Type: files; Name: "{autoprograms}\ValEngine BR.lnk"
Type: files; Name: "{autodesktop}\ValEngine BR.lnk"

[Files]
Source: "{#Pacote}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion
; a drill that was changed stays as it is
Source: "..\..\extras\drills\*.drill"; DestDir: "{app}\drills"; Flags: onlyifdoesntexist uninsneveruninstall

[Dirs]
Name: "{app}\beatmaps"; Flags: uninsneveruninstall

[Icons]
Name: "{autoprograms}\ClaysValEngine"; Filename: "{app}\ValEngine.exe"
Name: "{autodesktop}\ClaysValEngine"; Filename: "{app}\ValEngine.exe"

[Run]
Filename: "{app}\ValEngine.exe"; Description: "{cm:LaunchProgram,ClaysValEngine}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; what was read from VALORANT; the drills, the songs and the settings stay
Type: filesandordirs; Name: "{app}\data"
Type: filesandordirs; Name: "{app}\play\extractor"
Type: filesandordirs; Name: "{app}\play\previous"
