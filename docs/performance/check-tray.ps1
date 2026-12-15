#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ShareY,
    [Parameter(Mandatory)][string]$BaselineShareY,
    [string]$Output = (Join-Path $PWD 'tray-delta.csv'),
    [ValidateRange(1,15)][int]$Pairs = 3,
    [ValidateRange(0,65536)][int]$PrivateToleranceKiB = 256,
    [ValidateRange(0,65536)][int]$TotalToleranceKiB = 1024
)
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot/compare.ps1" -ShareY $ShareY -BaselineShareY $BaselineShareY -Pairs $Pairs -Output $Output
$rows = Import-Csv -LiteralPath $Output | Where-Object { [int]$_.Pair -gt 0 }
function Get-MedianBytes([long[]]$Values) {
    $sorted = @($Values | Sort-Object)
    if (!$sorted.Count) { throw 'No memory readings' }
    $middle = [int][math]::Floor($sorted.Count / 2)
    if ($sorted.Count % 2) { return $sorted[$middle] }
    return ($sorted[$middle-1] + $sorted[$middle]) / 2
}
$failed = $false
foreach ($counter in 'PrivateWSBytes','WorkingSetBytes') {
    $measurements = @{}
    foreach ($name in 'Baseline','ShareY') {
        $samples = @($rows | Where-Object App -eq $name | Group-Object Pair)
        if ($samples.Count -ne $Pairs) { throw "Incomplete benchmark for $name" }
        $values = foreach ($sample in $samples) {
            if ($sample.Count -ne 3) { throw 'Incomplete sample' }
            Get-MedianBytes ($sample.Group.$counter)
        }
        $measurements[$name] = Get-MedianBytes $values
    }
    $delta = ($measurements.ShareY - $measurements.Baseline) / 1KB
    $threshold = if ($counter -eq 'PrivateWSBytes') { $PrivateToleranceKiB } else { $TotalToleranceKiB }
    $line = '{0} | baseline {1:N2} MiB | current {2:N2} MiB | delta {3:N1} KiB | tolerance {4} KiB' -f
        $counter, ($measurements.Baseline/1MB), ($measurements.ShareY/1MB), $delta, $threshold
    Write-Host $line
    if ($env:GITHUB_STEP_SUMMARY) { Add-Content -LiteralPath $env:GITHUB_STEP_SUMMARY -Value "$line  " }
    if ($delta -gt $threshold) { $failed = $true }
}
if ($failed) { throw 'ShareY tray working set exceeded the comparison tolerance. Inspect the paired readings.' }
