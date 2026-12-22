; Inno Setup script for the MSG Windows installer (every plugin in the pack).
; CMake writes the list of plugins (build\delete-old.iss) and CI puts them all in dist-stage\VST3.
; Built in CI with:  ISCC.exe /O"dist-installer" /DAppVersion=1.0.0 installer\windows\MSG.iss
; (paths below are relative to this file's folder)

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif

[Setup]
AppId={{DED8DA32-E511-498C-8D07-55FDDEBE2A49}
AppName=MSG
AppVersion={#AppVersion}
AppPublisher=AutismIdol
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
; Shows the MSG licence. People must agree before it installs.
LicenseFile=..\..\LICENSE.txt
OutputBaseFilename=MSG-Installer-Windows
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
UninstallDisplayName=MSG plugin pack (VST3)

[InstallDelete]
; Remove older copies first so updates never leave old versions behind.
; MSG Master is the old name of Master Enhancer.
; This does not touch AUTISMIDOL AUTOTUNE, so old projects that use it still open.
Type: filesandordirs; Name: "{commoncf64}\VST3\MSG Master.vst3"
#include "..\..\build\delete-old.iss"

[Files]
Source: "..\..\dist-stage\VST3\*"; DestDir: "{commoncf64}\VST3"; Flags: recursesubdirs createallsubdirs ignoreversion

[Messages]
SetupWindowTitle=MSG Setup
FinishedLabelNoIcons=The MSG plugins are installed. Rescan your plugins in your DAW. You will find them under AutismIdol.
