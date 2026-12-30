# Test within a disposable hosted Windows account, never on a developer's desktop.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Work)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or
    $env:RUNNER_OS -ne 'Windows' -or !$env:RUNNER_TEMP -or ![Environment]::Is64BitProcess) {
    throw 'Installation tests require an isolated GitHub-hosted Windows x64 runner.'
}
$base = (Get-Item -LiteralPath $Work).FullName
if ($base -ne (Join-Path $env:RUNNER_TEMP 'sharey-build')) { throw 'Unexpected test directory.' }
$setup = "$base\out\ShareY-1.0.0-Setup-x64.exe"
$source = "$base\payload\ShareY 1.0.0"
$root = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Programs\ShareY\Desktop'
$start = Join-Path ([Environment]::GetFolderPath('Programs')) 'ShareY.lnk'
$desktop = Join-Path ([Environment]::GetFolderPath('DesktopDirectory')) 'ShareY.lnk'
$reg = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Bodring.ShareY.Desktop_is1'
$machine = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Bodring.ShareY.Desktop_is1'
function Get-AutoStartCommand {
    (Get-ItemProperty -LiteralPath 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -ErrorAction SilentlyContinue).'ShareY Preview 4'
}
foreach ($p in $root,$start,$desktop,$reg,$machine) {
    if (Test-Path -LiteralPath $p) { throw "Unexpected prior installation or shortcut at $p" }
}
if ((Get-Process -Name ShareY -ErrorAction SilentlyContinue) -or (Get-AutoStartCommand)) { throw 'Existing profile.' }
$expected = @{}
foreach ($file in Get-ChildItem -LiteralPath $source -File -Force -Recurse) {
    $expected[$file.FullName.Substring($source.Length + 1)] = (Get-FileHash -LiteralPath $file.FullName).Hash
}
if ($expected.Count -ne 248) { throw 'Wrong payload.' }
$wsh = New-Object -ComObject WScript.Shell
function Test-InstalledFiles([string]$Language) {
    foreach ($k in $expected.Keys) {
        if ((Get-FileHash -LiteralPath "$root\$k").Hash -cne $expected[$k]) { throw "Installed file differs: $k" }
    }
    $entry = Get-ItemProperty -LiteralPath $reg
    if ($entry.InstallLocation.TrimEnd('\') -ne $root -or $entry.DisplayVersion -ne '1.0.0' -or
        $entry.DisplayName -notlike 'ShareY*' -or (Test-Path -LiteralPath $machine) -or (Get-AutoStartCommand)) {
        throw 'Uninstall record or startup mismatch.'
    }
    if ($entry.'Inno Setup: Language' -ne $Language) { throw "Unexpected installer language for $Language." }
    if (!(Test-Path -LiteralPath $start) -or $wsh.CreateShortcut($start).TargetPath -ne "$root\ShareY.exe") {
        throw 'Start shortcut missing or incorrect.'
    }
}
function Invoke-SetupCheck([string]$Name,[string[]]$Options,[switch]$Blocked,[switch]$Remove) {
    $file = $setup
    if ($Remove) {
        $file = (Get-ItemProperty -LiteralPath $reg).UninstallString.Trim('"')
        if ($file -ne (Join-Path $root 'unins000.exe') -or !(Test-Path -LiteralPath $file -PathType Leaf)) {
            throw 'Unexpected uninstaller path.'
        }
    }
    $log = "$base\$Name.log"
    $arguments = @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="{0}"' -f $log)) + $Options
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $proc = Start-Process -FilePath $file -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
    Write-Output "$Name exit $($proc.ExitCode) after $($timer.ElapsedMilliseconds) ms"
    if (($proc.ExitCode -eq 0) -eq $Blocked.IsPresent) {
        if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Tail 24 }
        throw "Unexpected result in $Name"
    }
}
function Test-Removal {
    foreach ($k in $expected.Keys) {
        if (Test-Path -LiteralPath "$root\$k") { throw "Uninstall left a program file: $k" }
    }
    foreach ($p in $reg,$machine,$start,"$root\unins000.exe","$root\unins000.dat") {
        if (Test-Path -LiteralPath $p) { throw "Uninstall did not remove $p" }
    }
}
$foreign = Join-Path $base 'Копия Portable'
$null = [IO.Directory]::CreateDirectory("$foreign\Data")
[IO.File]::WriteAllText("$foreign\ShareY.exe",'portable')
[IO.File]::WriteAllText("$foreign\Data\settings.ini",'portable-data')
Invoke-SetupCheck 'protect-portable' @('/LANG=en',('/DIR="{0}"' -f $foreign)) -Blocked
if ((Test-Path -LiteralPath $reg) -or [IO.File]::ReadAllText("$foreign\ShareY.exe") -cne 'portable' -or
    [IO.File]::ReadAllText("$foreign\Data\settings.ini") -cne 'portable-data' -or
    (Get-ChildItem -LiteralPath $foreign -File -Recurse -Force).Count -ne 2) { throw 'Portable copy was touched.' }
Invoke-SetupCheck 'fresh-en' @('/LANG=en')
Test-InstalledFiles 'en'
if ((Test-Path -LiteralPath $desktop) -or (Test-Path -LiteralPath "$root\Data")) { throw 'Unexpected desktop link or bundled profile.' }
Write-Output 'Fresh per-user installation, all 248 files and Start menu OK.'
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class InstalledTray {
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    private static extern IntPtr FindWindow(string cls, string title);
    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(IntPtr window, out uint pid);
    [DllImport("user32.dll")]
    private static extern bool PostMessageW(IntPtr window, uint msg, IntPtr w, IntPtr l);
    public static bool Check(int pid, bool close) {
        var h = FindWindow("ShareY_Preview_4_Tray", "ShareY");
        uint owner;
        if (h == IntPtr.Zero || GetWindowThreadProcessId(h, out owner) == 0 || owner != pid) return false;
        return !close || PostMessageW(h, 0x10, IntPtr.Zero, IntPtr.Zero);
    }
}
"@
$proc = Start-Process -FilePath "$root\ShareY.exe" -ArgumentList '--tray' -WorkingDirectory $root -WindowStyle Hidden -PassThru
try {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    while (![InstalledTray]::Check($proc.Id,$false) -and !$proc.HasExited -and $clock.ElapsedMilliseconds -lt 12000) {
        Start-Sleep -Milliseconds 100
    }
    if (![InstalledTray]::Check($proc.Id,$false)) { throw 'Cannot locate the installed tray.' }
    Invoke-SetupCheck 'protect-running' @('/LANG=en') -Blocked
    if (![InstalledTray]::Check($proc.Id,$false)) { throw 'Setup interrupted the running application.' }
    $second = Start-Process -FilePath "$root\ShareY.exe" -ArgumentList '--capture' -WorkingDirectory $root -WindowStyle Hidden -PassThru
    if (!$second.WaitForExit(10000) -or $second.ExitCode -ne 0) { throw 'Activation failed.' }
    $clock.Restart()
    do {
        Start-Sleep -Milliseconds 125
        $proc.Refresh()
    } while ($proc.MainWindowTitle -ne 'ShareY' -and !$proc.HasExited -and $clock.ElapsedMilliseconds -lt 10000)
    if ($proc.MainWindowTitle -ne 'ShareY') { throw 'ShareY window missing.' }
    Write-Output 'Installed copy launched, rejected a concurrent repair and activated its main window.'
} finally {
    if (!$proc.HasExited -and [InstalledTray]::Check($proc.Id,$true)) {
        if (!$proc.WaitForExit(10000)) { throw 'Tray did not close.' }
    }
}
if (!$proc.HasExited -or $proc.ExitCode -ne 0) { throw 'Unclean application shutdown.' }
$profilePath = "$root\Data\settings.ini"
$profileHash = (Get-FileHash -LiteralPath $profilePath).Hash
$photo = "$root\Data\Тест снимка.png"
Copy-Item -LiteralPath "$source\Browser\Chromium\icon.png" -Destination $photo
function Test-PersonalFiles {
    if ((Get-FileHash -LiteralPath $profilePath).Hash -ne $profileHash -or
        (Get-FileHash -LiteralPath $photo).Hash -ne $expected['Browser\Chromium\icon.png']) { throw 'User files changed.' }
}
# Change one installed text file to verify that repair restores the package bytes.
[IO.File]::AppendAllText("$root\LICENSE", 'test marker')
foreach ($language in 'ru','de','es','fr','zh') {
    Invoke-SetupCheck "repair-$language" @("/LANG=$language",'/TASKS=desktopicon')
    Test-InstalledFiles $language
    Test-PersonalFiles
    if (!(Test-Path -LiteralPath $desktop) -or $wsh.CreateShortcut($desktop).TargetPath -ne "$root\ShareY.exe") {
        throw 'Optional desktop link missing or incorrect.'
    }
}
Invoke-SetupCheck 'remove' @() -Remove
Test-Removal
Test-PersonalFiles
if (Test-Path -LiteralPath $desktop) { throw 'Desktop shortcut survived removal.' }
# Existing unrelated links belong to the user even when they share our name.
[IO.File]::WriteAllText($desktop, 'existing desktop file')
Invoke-SetupCheck 'reinstall' @('/LANG=en','/TASKS=desktopicon')
Test-InstalledFiles 'en'
Test-PersonalFiles
if ([IO.File]::ReadAllText($desktop) -cne 'existing desktop file') { throw 'Existing desktop link replaced.' }
Invoke-SetupCheck 'final-remove' @() -Remove
Test-Removal
Test-PersonalFiles
if ([IO.File]::ReadAllText($desktop) -cne 'existing desktop file') { throw 'Existing desktop link lost.' }
Write-Output 'Six languages, file repair, two uninstalls, reinstall and preservation of Data and unrelated links OK.'
