; Compile with Inno Setup 6 after running scripts/build.ps1.
; The resulting installer is NOT signed. The release draft documents the unsigned installer.
#define AppName "ThemeFlip"
#define AppVersion GetStringFileInfo(SourcePath + "..\dist\ThemeFlip.exe", "ProductVersion")
#define SourceDir "..\dist"
[Setup]
AppId=ThemeFlip.NativeApp
AppName={#AppName}
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
AppPublisher=ThemeFlip
DefaultDirName={localappdata}\Programs\ThemeFlip
DefaultGroupName=ThemeFlip
PrivilegesRequired=lowest
OutputDir=..\dist
OutputBaseFilename=ThemeFlipSetup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\ThemeFlip.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
SetupIconFile=..\assets\themeflip.ico
DisableProgramGroupPage=yes
[Tasks]
Name: "desktopicon"; Description: "Create a desktop quick-toggle shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked
[Files]
Source: "{#SourceDir}\ThemeFlip.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\ThemeFlipToggle.exe"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{autoprograms}\ThemeFlip"; Filename: "{app}\ThemeFlip.exe"; Comment: "Open ThemeFlip controls"
Name: "{autoprograms}\ThemeFlip Quick Toggle"; Filename: "{app}\ThemeFlipToggle.exe"; Comment: "Switch Windows light/dark mode instantly"
Name: "{autodesktop}\ThemeFlip"; Filename: "{app}\ThemeFlipToggle.exe"; Tasks: desktopicon; Comment: "Double-click to switch light and dark mode"
