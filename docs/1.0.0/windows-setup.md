# Windows x64 installer for ShareY 1.0.0

[Download Setup EXE](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-Setup-x64.exe) · [Download Portable ZIP](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-win-x64.zip) · [Checksums for ZIP archives](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-SHA256.txt)

| File | Size | SHA-256 |
| --- | ---: | --- |
| `ShareY-1.0.0-Setup-x64.exe` | 18,035,208 bytes | `97993ab1769380adcbea6d2b9fd9d1b8db4efc891100bf1235ec00dee0872d38` |

Run the following command in PowerShell from the folder where you saved the installer. Compare the result with the value above. This release is unsigned.

~~~powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\ShareY-1.0.0-Setup-x64.exe
~~~

## Installation and removal

Exit ShareY from the tray first. Choose Setup for a Start menu entry and removal through Windows Settings. Setup installs for your account in `%LOCALAPPDATA%\Programs\ShareY\Desktop` by default. The desktop shortcut is optional. Setup checks for .NET Framework 4.8 before installation.

Use a separate folder from any portable copy. Existing settings are not imported automatically. ShareY keeps settings in `Data` next to the executable and saves screenshots under Pictures by default. Reinstalling restores the application files. Uninstalling keeps your profile and captures. Back up your data before moving an existing profile.

## Build and test

The installer was added after the original release. The [packaging scripts](https://github.com/Bodring/ShareY/tree/c21e754155380b4f151514960b040cbacdc20435/preview/setup) wrap the [original ZIP](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-win-x64.zip) from [tag v1.0.0](https://github.com/Bodring/ShareY/tree/v1.0.0). The application files are identical in both downloads.

With PowerShell 7 and [Inno Setup](https://jrsoftware.org/inno-setup/downloads) 7.1.1 x64 installed, run these commands from the root of the packaging commit. Choose a new working directory on each build.

~~~powershell
$zip = Join-Path $env:TEMP 'ShareY-1.0.0-win-x64.zip'
Invoke-WebRequest 'https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-win-x64.zip' -OutFile $zip
$work = Join-Path $env:TEMP ('sharey-build-' + [guid]::NewGuid().ToString('N'))
./preview/setup/build.ps1 -Archive $zip -Work $work -ISCC 'C:\Program Files\Inno Setup 7\ISCC.exe'
~~~

Adjust the compiler path to match the local installation. The build checks the ZIP hash before extracting it. The published EXE checksum applies to the file on GitHub. Independently generated installers may have different checksums.

The [Windows test](https://github.com/Bodring/ShareY/actions/runs/52780705835/job/163368577488) verified the installed copies of all 248 files against the ZIP, opened the main window and checked both shortcuts. It also covered all six installer languages in silent mode, repairing a modified file, protecting a portable copy, detecting a running instance, and preserving settings and a sample image through two uninstalls and a reinstall.

[Build workflow](../../.github/workflows/windows-setup.yml) · [Application build](../../preview/framework/README.md) · [Release notes](https://github.com/Bodring/ShareY/releases/tag/v1.0.0)
