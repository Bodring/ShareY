#requires -Version 7.2
# Summarize the per-launch medians. Accept both comma and dot decimals.
param([string]$Csv = (Join-Path $PSScriptRoot 'tray.csv'))
$ErrorActionPreference = 'Stop'
function Get-Median([double[]]$Values) {
    $sorted = @($Values | Sort-Object)
    if (!$sorted.Count) { throw 'Empty sample' }
    $mid = [int][math]::Floor($sorted.Count / 2)
    if ($sorted.Count % 2) { return $sorted[$mid] }
    return ($sorted[$mid-1]+$sorted[$mid])/2
}
function Convert-Measurement([string]$Value) {
    return [double]::Parse($Value.Replace(',','.'),[cultureinfo]::InvariantCulture)
}
$rows = @(Import-Csv -LiteralPath $Csv | Where-Object { [int]$_.Pair -gt 0 })
$pairs = @($rows.Pair | ForEach-Object { [int]$_ } | Sort-Object -Unique)
if (!$pairs.Count -or $pairs[-1] -ne $pairs.Count -or $rows.Count -ne 6*$pairs.Count) {
    throw 'Expected complete pairs numbered 1..N'
}
$launches = foreach ($pair in $pairs) {
    foreach ($app in 'ShareY','ShareX') {
        $set = @($rows | Where-Object { [int]$_.Pair -eq $pair -and $_.App -eq $app } |
            Sort-Object { [int]$_.SampleSecond })
        if (($set.SampleSecond -join ',') -ne '8,9,10' -or @($set.InputIdleMs | Sort-Object -Unique).Count -ne 1) {
            throw "Incomplete run $pair ($app)"
        }
        [pscustomobject]@{
            App = $app
            Pair = $pair
            PrivateMiB = (Get-Median $set.PrivateWSBytes)/1MB
            WorkingSetMiB = (Get-Median $set.WorkingSetBytes)/1MB
            InputIdleMs = Convert-Measurement $set[0].InputIdleMs
            CpuAt10sMs = Convert-Measurement $set[2].CpuMs
        }
    }
}
foreach ($metric in 'PrivateMiB','WorkingSetMiB','InputIdleMs','CpuAt10sMs') {
    $valuesY = @($launches | Where-Object App -eq ShareY | ForEach-Object { $_.$metric } | Sort-Object)
    $valuesX = @($launches | Where-Object App -eq ShareX | ForEach-Object { $_.$metric } | Sort-Object)
    $y = Get-Median $valuesY
    $x = Get-Median $valuesX
    [pscustomobject]@{
        Metric = $metric
        Pairs = $pairs.Count
        ShareY = $y
        ShareX = $x
        MinY = $valuesY[0]
        MaxY = $valuesY[-1]
        MinX = $valuesX[0]
        MaxX = $valuesX[-1]
        ReductionPercent = [math]::Round(100*(1-$y/$x),2)
        RatioXtoY = [math]::Round($x/$y,2)
    }
}
