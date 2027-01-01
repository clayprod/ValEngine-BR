; O instalador: o pacote de tools/dev.ps1 package, mais os drills, a chave e os mapeamentos. Montado por .github/workflows/release.yml.
;   ISCC /DVersao=1.17.00 /DPacote=<pasta ValEngine pronta> /O<saida> tools\installer\ValEngine.iss
[Setup]
AppId={{7B0E5C52-3D0B-4D0E-9C6E-5B1E6A7C2F11}
AppName=ValEngine BR
AppVersion={#Versao}
AppPublisher=clayprod
AppPublisherURL=https://github.com/clayprod/ValEngine-BR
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
OutputBaseFilename=ValEngine-BR-Instalador
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Messages]
ptbr.WelcomeLabel2=Instala o [name/ver] neste computador.%n%nO VALORANT precisa estar instalado: na primeira vez, o ValEngine le dele os mapas, as armas e os sons. Isso leva alguns minutos e ocupa cerca de 10 GB na pasta escolhida.%n%nFeche o VALORANT antes de abrir o ValEngine.

[Files]
Source: "{#Pacote}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion
; um drill mudado pela pessoa fica como ela deixou
Source: "..\..\extras\drills\*.drill"; DestDir: "{app}\drills"; Flags: onlyifdoesntexist uninsneveruninstall

[Dirs]
Name: "{app}\beatmaps"; Flags: uninsneveruninstall

[Icons]
Name: "{autoprograms}\ValEngine BR"; Filename: "{app}\ValEngine.exe"
Name: "{autodesktop}\ValEngine BR"; Filename: "{app}\ValEngine.exe"

[Run]
Filename: "{app}\ValEngine.exe"; Description: "{cm:LaunchProgram,ValEngine BR}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; o que foi lido do VALORANT; os drills, as musicas e as configuracoes ficam
Type: filesandordirs; Name: "{app}\data"
Type: filesandordirs; Name: "{app}\play\extractor"
Type: filesandordirs; Name: "{app}\play\previous"
