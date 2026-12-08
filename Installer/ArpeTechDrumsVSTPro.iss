[Setup]
AppId={{B7E4C1D9-3A5F-4E28-9C6B-1F0D8A2E7B43}
AppName=ArpeTechDrumsVST Pro
AppVersion=1.0.1
AppPublisher=Patrick JAILLET - MetaGLSL
AppCopyright=Copyright (c) 2026 Patrick JAILLET - MetaGLSL
DefaultDirName={autopf}\MetaGLSL\ArpeTechDrumsVST Pro
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename=ArpeTechDrumsVSTPro-1.0.1-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.14393
PrivilegesRequired=admin
WizardStyle=modern slate hidebevels
WizardBackImageFile=Art\back.png
WizardImageFile=Art\side.png
WizardSmallImageFile=Art\small.png
DisableWelcomePage=no
SetupIconFile=Art\app.ico
UninstallDisplayIcon={app}\ArpeTechDrumsVST Pro.exe
UsedUserAreasWarning=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in"; Types: full custom
Name: "standalone"; Description: "Standalone application"; Types: full custom
Name: "content"; Description: "Factory sound library"; Types: full custom; Flags: fixed

[Files]
Source: "..\build\release\ArpeTechDrumsVSTPro_artefacts\Release\VST3\ArpeTechDrumsVST Pro.vst3\*"; DestDir: "{commoncf64}\VST3\ArpeTechDrumsVST Pro.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\build\release\ArpeTechDrumsVSTPro_artefacts\Release\Standalone\ArpeTechDrumsVST Pro.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\NOTICE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\release\Content\Samples\*"; DestDir: "{commonappdata}\MetaGLSL\ArpeTechDrumsVST Pro\Samples"; Components: content; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\Presets\*"; DestDir: "{commonappdata}\MetaGLSL\ArpeTechDrumsVST Pro\Presets"; Components: content; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "Art\button_*.bmp"; Flags: dontcopy

[Icons]
Name: "{autoprograms}\ArpeTechDrumsVST Pro"; Filename: "{app}\ArpeTechDrumsVST Pro.exe"; Components: standalone

[Code]
var
  BackPlate, NextPlate, CancelPlate: TBitmapImage;

procedure LoadPlate(Plate: TBitmapImage; Name: String);
begin
  ExtractTemporaryFile('button_' + Name + '.bmp');
  Plate.Bitmap.LoadFromFile(ExpandConstant('{tmp}\button_') + Name + '.bmp');
end;

function CreatePlate(Native: TNewButton; Name: String): TBitmapImage;
begin
  Result := TBitmapImage.Create(WizardForm);
  Result.Parent := Native.Parent;
  Result.SetBounds(Native.Left, Native.Top, Native.Width, Native.Height);
  Result.Stretch := True;
  Result.Cursor := crHand;
  LoadPlate(Result, Name);
  Native.Left := -4 * Native.Width;
end;

procedure PlateClick(Sender: TObject);
var
  Native: TNewButton;
begin
  if Sender = BackPlate then
    Native := WizardForm.BackButton
  else if Sender = NextPlate then
    Native := WizardForm.NextButton
  else
    Native := WizardForm.CancelButton;
  if Native.Enabled and Native.Visible then
    Native.OnClick(Native);
end;

procedure InitializeWizard;
begin
  BackPlate := CreatePlate(WizardForm.BackButton, 'back');
  NextPlate := CreatePlate(WizardForm.NextButton, 'next');
  CancelPlate := CreatePlate(WizardForm.CancelButton, 'cancel');
  BackPlate.OnClick := @PlateClick;
  NextPlate.OnClick := @PlateClick;
  CancelPlate.OnClick := @PlateClick;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpReady then
    LoadPlate(NextPlate, 'install')
  else if CurPageID = wpFinished then
    LoadPlate(NextPlate, 'finish')
  else
    LoadPlate(NextPlate, 'next');
  BackPlate.Visible := WizardForm.BackButton.Visible;
  NextPlate.Visible := WizardForm.NextButton.Visible;
  CancelPlate.Visible := WizardForm.CancelButton.Visible;
end;
