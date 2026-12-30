#requires -Version 7.2
[CmdletBinding()]
param([Parameter(Mandatory)][ValidateSet('A','B')][string]$Series)
$ErrorActionPreference = 'Stop'
if (!$IsWindows -or ![Environment]::Is64BitProcess -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or
    $env:GITHUB_ACTIONS -ne 'true' -or !$env:RUNNER_TEMP) {
    throw 'Use the comparison workflow on a fresh GitHub-hosted Windows x64 runner.'
}
if (Get-Process -Name 'ShareX','ShareY','ShareY Preview','LiteCapture' -ErrorAction SilentlyContinue) {
    throw 'Unexpected running instance.'
}
$session = (Get-Process -Id $PID).SessionId
if (!(Get-Process -Name explorer -ErrorAction SilentlyContinue | Where-Object SessionId -eq $session)) {
    throw 'An Explorer session is needed to measure the notification area.'
}
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$top = Join-Path $env:RUNNER_TEMP "ShareY-compare-$Series"
if (Test-Path -LiteralPath $top) { throw 'The test must start with a clean workspace.' }
$out = New-Item -ItemType Directory -Path "$top\results"
$spec = @{
    ShareY = @{
        Path = 'Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-win-x64.zip'
        Hash = '2b2d9c6cc3fd4d52cdc008ba827e047ed469f72c07a7b7949998a2de90cf1beb'
        Exe = 'ShareY 1.0.0\ShareY.exe'; Files = 248; Bytes = 52339301
    }
    ShareX = @{
        Path = 'ShareX/ShareX/releases/download/v22.5.0/ShareX-22.5.0-portable-x64.zip'
        Hash = '52c398b3fc544c5ee37530f6272f52913aec0ea1dc7666ee50de2ab78bf0df4e'
        Exe = 'ShareX.exe'; Files = 852; Bytes = 541772399
    }
}
$bins = @{}
$packages = foreach ($name in 'ShareY','ShareX') {
    $item = $spec[$name]
    $url = "https://github.com/$($item.Path)"
    $zip = "$top\$name.zip"
    Invoke-WebRequest -Uri $url -OutFile $zip -MaximumRetryCount 2 -RetryIntervalSec 5
    if ((Get-FileHash -LiteralPath $zip).Hash -ne $item.Hash) { throw "Unexpected package for $name" }
    $dir = "$top\$name"
    [IO.Compression.ZipFile]::ExtractToDirectory($zip,$dir)
    $files = @(Get-ChildItem -LiteralPath $dir -Recurse -File -Force)
    $total = ($files | Measure-Object Length -Sum).Sum
    if ($total -ne $item.Bytes -or $files.Count -ne $item.Files) { throw "Unexpected file set for $name" }
    $bins[$name] = Join-Path $dir $item.Exe
    [pscustomobject]@{
        App = $name; Url = $url; SHA256 = $item.Hash; ZIPBytes = (Get-Item -LiteralPath $zip).Length
        Files = $files.Count; UnpackedBytes = [long]$total
        FileVersion = [Diagnostics.FileVersionInfo]::GetVersionInfo($bins[$name]).FileVersion.Trim()
    }
}
$packages | Export-Csv -LiteralPath "$out\packages.csv" -NoTypeInformation
if (!(Test-Path -LiteralPath "$top\ShareX\Portable" -PathType Leaf)) { throw 'Expected the portable ShareX marker.' }
# Dismiss first-use screens before measurement. Allow normal profile loading and saving.
$dirX = New-Item -ItemType Directory -Path "$top\ShareX\ShareX"
'{"ShowStartScreen":false,"ShowIconPackPrompt":false,"AutoCheckUpdate":false}' |
    Set-Content -LiteralPath "$dirX\ApplicationConfig.json" -Encoding utf8NoBOM
$os = Get-CimInstance Win32_OperatingSystem
$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
[ordered]@{
    Series = $Series; OS = $os.Caption; Build = $os.Version; CPU = $cpu.Name
    LogicalProcessors = [Environment]::ProcessorCount; MemoryKiB = $os.TotalVisibleMemorySize
    Runtime = [Environment]::Version.ToString(); PowerShell = $PSVersionTable.PSVersion.ToString()
    Image = $env:ImageVersion; RunId = $env:GITHUB_RUN_ID; Source = $env:GITHUB_SHA
} | ConvertTo-Json | Set-Content -LiteralPath "$out\machine-$Series.json" -Encoding utf8NoBOM
Add-Type -Path "$PSScriptRoot\WindowsTray.cs"
for ($p = 0; $p -le 8; $p++) {
    $order = if (($p % 2 -eq 1) -eq ($Series -eq 'A')) { 'ShareY','ShareX' } else { 'ShareX','ShareY' }
    foreach ($i in 0,1) {
        $app = $order[$i]
        $rows = [WindowsTray]::Run($bins[$app], ($app -eq 'ShareY'), $p, $i+1)
        $rows | Export-Csv -LiteralPath "$out\measurements-$Series.csv" -NoTypeInformation -Append
        $m = $rows[1]
        Write-Output "$Series $p $app response=$($m.HostMs) icon=$($m.TrayMs) hr=$($m.IconResult) private=$($m.PrivateWSBytes) ws=$($m.WSBytes) open=$($m.OpenMs)"
        Start-Sleep -Milliseconds 600
    }
}
Write-Output 'Complete. Pair zero is the recorded warm-up.'
