; Inno Setup script for the MSG Windows installer (MSG, MSG Doubler, Master Enhancer and Bass Enhancer).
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
OutputBaseFilename=MSG-Installer-Windows
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
UninstallDisplayName=MSG, MSG Doubler, Master Enhancer and Bass Enhancer (VST3 plugins)

[InstallDelete]
; Remove older copies first so updates never leave old versions behind.
; MSG Master is the old name of Master Enhancer.
; This does not touch AUTISMIDOL AUTOTUNE, so old projects that use it still open.
Type: filesandordirs; Name: "{commoncf64}\VST3\MSG.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\MSG Master.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\MSG Doubler.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Master Enhancer.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Bass Enhancer.vst3"

[Files]
Source: "..\..\build\MSG_artefacts\Release\VST3\MSG.vst3\*"; \
    DestDir: "{commoncf64}\VST3\MSG.vst3"; \
    Flags: recursesubdirs ignoreversion
Source: "..\..\build\MSGDoubler_artefacts\Release\VST3\MSG Doubler.vst3\*"; \
    DestDir: "{commoncf64}\VST3\MSG Doubler.vst3"; \
    Flags: recursesubdirs ignoreversion
Source: "..\..\build\MasterEnhancer_artefacts\Release\VST3\Master Enhancer.vst3\*"; \
    DestDir: "{commoncf64}\VST3\Master Enhancer.vst3"; \
    Flags: recursesubdirs ignoreversion
Source: "..\..\build\BassEnhancer_artefacts\Release\VST3\Bass Enhancer.vst3\*"; \
    DestDir: "{commoncf64}\VST3\Bass Enhancer.vst3"; \
    Flags: recursesubdirs ignoreversion

[Messages]
SetupWindowTitle=MSG Setup
FinishedLabelNoIcons=MSG, MSG Doubler, Master Enhancer and Bass Enhancer are installed. Rescan your plugins in your DAW. You will find them under AutismIdol.
