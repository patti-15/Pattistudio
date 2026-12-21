; Patti'studio Windows installer (DIST-001). Inno Setup 6.
; Build: iscc /DAppVersion=0.1.123 /DSourceDir=..\dist\Pattistudio /DOutputDir=..\installer-out pattistudio.iss
;
; Per-user install (no administrator prompt), so the in-app updater can run
; the next setup silently. Projects (.mlt files) and settings live outside
; the program folder and are never touched by install, update or uninstall.
;
; This program is free software: you can redistribute it and/or modify it
; under the terms of the GNU General Public License version 3 or later.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\dist\Pattistudio"
#endif
#ifndef OutputDir
  #define OutputDir "..\installer-out"
#endif

[Setup]
AppId={{7B3E4F2A-5C1D-4E8B-9A6F-2D0C8E1B5A47}
AppName=Patti'studio
AppVersion={#AppVersion}
AppVerName=Patti'studio {#AppVersion}
AppPublisher=Patti'studio
AppPublisherURL=https://github.com/patti-15/Pattistudio
AppUpdatesURL=https://github.com/patti-15/Pattistudio/releases
DefaultDirName={localappdata}\Programs\Pattistudio
; Always the per-user default folder: the [InstallDelete] entries below must
; only ever see Patti'studio's own folder.
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
SetupIconFile=..\app\packaging\windows\pattistudio.ico
UninstallDisplayIcon={app}\bin\pattistudio.exe
UninstallDisplayName=Patti'studio
; GPL v3: using the program needs no acceptance, so there is no "I accept"
; page. The license is installed as COPYING.txt and shown in Help > About.
Compression=lzma2/max
SolidCompression=yes
OutputDir={#OutputDir}
OutputBaseFilename=Pattistudio-{#AppVersion}-Setup
CloseApplications=yes
RestartApplications=no
ShowLanguageDialog=no

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "tr"; MessagesFile: "compiler:Languages\Turkish.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[InstallDelete]
; Program files only: remove the previous version's QML, plugins and
; libraries so no stale file from an older build is loaded after an update.
Type: filesandordirs; Name: "{app}\bin"
Type: filesandordirs; Name: "{app}\lib"
Type: filesandordirs; Name: "{app}\share"
#ifdef WithCreative
Type: filesandordirs; Name: "{app}\PattiCreative\_internal"
#endif

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
#ifdef WithCreative
Name: "{autoprograms}\Patti Hub"; Filename: "{app}\PattiCreative\PattiHub.exe"
Name: "{autoprograms}\Pattimage"; Filename: "{app}\PattiCreative\Pattimage.exe"
Name: "{autoprograms}\PattiConvertor"; Filename: "{app}\PattiCreative\PattiConvertor.exe"
#endif
Name: "{autoprograms}\Patti'studio"; Filename: "{app}\bin\pattistudio.exe"
Name: "{autodesktop}\Patti'studio"; Filename: "{app}\bin\pattistudio.exe"; Tasks: desktopicon

[Run]
; Older Studio updaters also pass /RELAUNCH. Always return to Hub in the suite.
#ifdef WithCreative
Filename: "{app}\PattiCreative\PattiHub.exe"; Description: "{cm:LaunchProgram,Patti Hub}"; Flags: nowait postinstall skipifsilent
Filename: "{app}\PattiCreative\PattiHub.exe"; Flags: nowait; Check: WantsRelaunch
#else
Filename: "{app}\bin\pattistudio.exe"; Description: "{cm:LaunchProgram,Patti'studio}"; Flags: nowait postinstall skipifsilent
Filename: "{app}\bin\pattistudio.exe"; Flags: nowait; Check: WantsRelaunch
#endif

[Code]
function WantsRelaunch: Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/RELAUNCH') = 0 then
      Result := True;
end;
