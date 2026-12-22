; Instalador de Claraboya Toms (Windows). Lo compila GitHub Actions con Inno Setup 6:
;   ISCC /DAppVersion=1.0.0 /DBuildNumber=12 installer\ClaraboyaToms.iss
; Instala el plugin en la carpeta VST3 común.
; Si ya estaba instalado, lo actualiza (avisa si Cubase tiene el plugin abierto).

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef BuildNumber
  #define BuildNumber "0"
#endif

#define AppName "Claraboya Toms"
#define SrcDir  "..\build\ClaraboyaToms_artefacts\Release"

[Setup]
AppId={{B2D7C1E4-93A6-4F0B-8E57-3C61D9A8F274}
AppName={#AppName}
AppVersion={#AppVersion} (build {#BuildNumber})
AppVerName={#AppName} {#AppVersion} (build {#BuildNumber})
AppPublisher=Claraboya Estudio
AppPublisherURL=https://claraboyaestudio.netlify.app
AppSupportURL=https://github.com/joaquinnachman/claraboya-toms
VersionInfoVersion={#AppVersion}.{#BuildNumber}
DefaultDirName={autopf}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\salida
OutputBaseFilename=ClaraboyaToms-Instalador
SetupIconFile=..\Resources\brand\icono.ico
UninstallDisplayIcon={app}\icono.ico
UninstallDisplayName={#AppName}
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
; Si Cubase tiene abierto el plugin, el instalador lo avisa
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll,*.vst3
RestartApplications=no

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
Source: "..\Resources\brand\icono.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LEEME.md"; DestDir: "{app}"; DestName: "LEEME.txt"; Flags: ignoreversion
Source: "{#SrcDir}\VST3\{#AppName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; \
    Flags: ignoreversion recursesubdirs createallsubdirs restartreplace uninsrestartdelete

[Messages]
es.FinishedLabel=Listo. Abrí Cubase: Claraboya Toms aparece en los inserts, en Dynamics.
