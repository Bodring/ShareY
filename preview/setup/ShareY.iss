; Build with build.ps1 from the pinned release archive. No user profile is packaged.
#if (PREPROCVER < 0x07010100) || (PREPROCVER >= 0x07010200)
  #error Inno Setup 7.1.1 is required
#endif
#ifndef SourceRoot
  #error Pass the extracted release directory through build.ps1
#endif
#define Version "1.0.0"
#define ProductId "Bodring.ShareY.Desktop"

[Setup]
AppId={#ProductId}
AppName=ShareY
AppVersion={#Version}
AppVerName=ShareY {#Version}
AppPublisher=Bodring
AppPublisherURL=https://github.com/Bodring/ShareY
AppSupportURL=https://github.com/Bodring/ShareY/issues
AppUpdatesURL=https://github.com/Bodring/ShareY/releases
VersionInfoVersion={#Version}.0
VersionInfoProductVersion={#Version}.0
VersionInfoProductName=ShareY
VersionInfoDescription=ShareY Setup
OutputBaseFilename=ShareY-{#Version}-Setup-x64
SetupArchitecture=x64
ArchitecturesAllowed=x64compatible
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\ShareY\Desktop
DisableDirPage=auto
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
UninstallDisplayIcon={app}\ShareY.exe
UninstallDisplayName=ShareY {#Version}
Compression=lzma2/max
SolidCompression=yes
SetupIconFile=..\..\src\ShareY.ico
WizardStyle=modern dynamic windows11
WizardSmallImageFile=..\..\Browser\Chromium\icon.png
ShowLanguageDialog=auto
LanguageDetectionMethod=uilanguage
SetupMutex=Local\Bodring.ShareY.Desktop.Setup
AppMutex=Local\ShareY_Preview_104_SideBySide
CloseApplications=no
RestartApplications=no
AllowUNCPath=no
AllowRootDirectory=no
ChangesAssociations=no

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "zh"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[CustomMessages]
en.NetRequired=ShareY requires .NET Framework 4.8 or later. Install it and run Setup again.
ru.NetRequired=Для ShareY нужен .NET Framework 4.8 или новее. Установите его и запустите мастер заново.
de.NetRequired=ShareY benötigt .NET Framework 4.8 oder höher. Installieren Sie es und starten Sie das Setup erneut.
es.NetRequired=ShareY requiere .NET Framework 4.8 o posterior. Instálelo y vuelva a ejecutar el instalador.
fr.NetRequired=ShareY nécessite .NET Framework 4.8 ou une version ultérieure. Installez-le et relancez le programme d’installation.
zh.NetRequired=ShareY 需要 .NET Framework 4.8 或更高版本。请先安装它，然后重新运行安装程序。
en.UnsafeFolder=Choose an empty local folder without links. Keep the portable copy and its settings in a separate folder.
ru.UnsafeFolder=Выберите пустую локальную папку без ссылок. Переносную копию и её настройки оставьте в отдельной папке.
de.UnsafeFolder=Wählen Sie einen leeren lokalen Ordner ohne Verknüpfungen. Bewahren Sie die portable Version und ihre Einstellungen separat auf.
es.UnsafeFolder=Elija una carpeta local vacía sin enlaces. Mantenga la versión portátil y sus ajustes en otra carpeta.
fr.UnsafeFolder=Choisissez un dossier local vide et sans liens. Conservez la version portable et ses réglages dans un dossier distinct.
zh.UnsafeFolder=请选择没有链接的本地空文件夹。请将便携版及其设置保留在单独的文件夹中。
en.KeepLocation=To move ShareY to a different folder, uninstall the installed copy first. Your settings will stay in its Data folder.
ru.KeepLocation=Чтобы сменить папку, сначала удалите установленную версию ShareY. Настройки останутся в её папке Data.
de.KeepLocation=Deinstallieren Sie ShareY, bevor Sie den Ordner wechseln. Die Einstellungen bleiben im bisherigen Ordner Data erhalten.
es.KeepLocation=Desinstale ShareY antes de cambiar la carpeta. Se conservarán los ajustes en la carpeta Data original.
fr.KeepLocation=Désinstallez ShareY avant de changer de dossier. Les réglages resteront dans le dossier Data d’origine.
zh.KeepLocation=如需更改安装位置，请先卸载已安装的 ShareY。设置将保留在原来的 Data 文件夹中。
en.NewerVersion=A newer version of ShareY is installed. Use its installer.
ru.NewerVersion=Уже установлена более новая версия ShareY. Используйте её установщик.
de.NewerVersion=Eine neuere Version von ShareY ist installiert. Verwenden Sie deren Installationsprogramm.
es.NewerVersion=Ya hay una versión más reciente de ShareY. Use su instalador.
fr.NewerVersion=Une version plus récente de ShareY est installée. Utilisez son programme d’installation.
zh.NewerVersion=已安装较新版本的 ShareY。请使用对应的安装程序。

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceRoot}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{userprograms}\ShareY"; Filename: "{app}\ShareY.exe"; WorkingDir: "{app}"; AppUserModelID: "ShareY.Preview.Portable.4"; Check: FreeLink('{userprograms}\ShareY.lnk')
Name: "{userdesktop}\ShareY"; Filename: "{app}\ShareY.exe"; WorkingDir: "{app}"; AppUserModelID: "ShareY.Preview.Portable.4"; Tasks: desktopicon; Check: FreeLink('{userdesktop}\ShareY.lnk')

[Run]
Filename: "{app}\ShareY.exe"; WorkingDir: "{app}"; Description: "{cm:LaunchProgram,ShareY}"; Flags: nowait postinstall skipifsilent unchecked

[Code]
const
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#ProductId}_is1';
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  RunName = 'ShareY Preview 4';
  ReparseFlag = $400;

function PathAttributes(Path: String): LongWord;
  external 'GetFileAttributesW@kernel32.dll stdcall';

function FreeLink(Path: String): Boolean;
begin
  Result := not FileExists(ExpandConstant(Path));
end;

function InitializeSetup(): Boolean;
begin
  Result := IsDotNetInstalled(net48, 0);
  if not Result then
    SuppressibleMsgBox(CustomMessage('NetRequired'), mbError, MB_OK, IDOK);
end;

function LocalTarget(Path: String): Boolean;
var
  Parent: String;
  Flags: LongWord;
begin
  Result := False;
  if (Length(Path) < 4) or (Length(Path) > 160) or (Copy(Path, 2, 2) <> ':\') then Exit;
  while Length(Path) > 3 do begin
    Flags := PathAttributes(Path);
    if (Flags <> $FFFFFFFF) and ((Flags and ReparseFlag) <> 0) then Exit;
    Parent := ExtractFileDir(Path);
    if Parent = Path then Exit;
    Path := Parent;
  end;
  Result := True;
end;

{ A fresh installation may reuse Data left by our uninstaller. Never adopt a
  portable directory, even if the user chooses it from the command line. }
function SafeContents(Root: String; Repair: Boolean; Depth: Integer): Boolean;
var
  Item: TFindRec;
  Child: String;
begin
  Result := False;
  if Depth > 24 then Exit;
  if FindFirst(AddBackslash(Root) + '*', Item) then begin
    try
      repeat
        if (Item.Name <> '.') and (Item.Name <> '..') then begin
          if (Item.Attributes and ReparseFlag) <> 0 then Exit;
          if (Depth = 0) and (CompareText(Item.Name, 'Data') = 0) and
              ((Item.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0) then begin
            { No file below Data is distributed or removed. }
          end else begin
            if not Repair then Exit;
            if (Item.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0 then begin
              Child := AddBackslash(Root) + Item.Name;
              if not SafeContents(Child, True, Depth + 1) then Exit;
            end;
          end;
        end;
      until not FindNext(Item);
    finally
      FindClose(Item);
    end;
  end;
  Result := True;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Folder, Existing: String;
  Repair: Boolean;
  Installed, Current: Int64;
begin
  Result := CustomMessage('UnsafeFolder');
  Folder := RemoveBackslashUnlessRoot(ExpandFileName(ExpandConstant('{app}')));
  if not LocalTarget(Folder) then Exit;
  Repair := RegQueryStringValue(HKCU, UninstallKey, 'InstallLocation', Existing) and (Existing <> '');
  if Repair then begin
    if CompareText(RemoveBackslashUnlessRoot(Existing), Folder) <> 0 then begin
      Result := CustomMessage('KeepLocation');
      Exit;
    end;
    if GetPackedVersion(AddBackslash(Folder) + 'ShareY.exe', Installed) and
       StrToVersion('{#Version}.0', Current) and (ComparePackedVersion(Installed, Current) > 0) then begin
      Result := CustomMessage('NewerVersion');
      Exit;
    end;
  end;
  if not SafeContents(Folder, Repair, 0) then Exit;
  Result := '';
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  Command, Exe: String;
begin
  { Leave other profiles, startup commands and every user-created file alone. }
  if Step <> usPostUninstall then Exit;
  Exe := '"' + ExpandConstant('{app}\ShareY.exe') + '"';
  if RegQueryStringValue(HKCU, RunKey, RunName, Command) and
     ((CompareText(Command, Exe + ' --tray') = 0) or (CompareText(Command, Exe + ' --capture') = 0)) then
    RegDeleteValue(HKCU, RunKey, RunName);
end;
