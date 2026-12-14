# Live SDR probe. No saved screenshots, clipboard, selection UI or user profile.
param([Parameter(Mandatory)][string]$Previous,[Parameter(Mandatory)][string]$Current,
      [Parameter(Mandatory)][string]$TestFolder)
$ErrorActionPreference='Stop'
$apps=@((Resolve-Path -LiteralPath "$Previous\LiteCapture.exe").Path,
        (Resolve-Path -LiteralPath "$Current\LiteCapture.exe").Path)
$folder=(New-Item -ItemType Directory -Path $TestFolder).FullName
$profile=(New-Item -ItemType Directory -Path "$folder\engine-test").FullName
[IO.File]::WriteAllLines("$profile\settings.ini",@('[Lite]','HDR=0','Cursor=1'),[Text.Encoding]::Unicode)
$log=Join-Path $folder 'engine-test.log'
function Read-FrameSample([string[]]$lines,[string]$step){
    $row=@($lines|Where-Object { $_.StartsWith("$step ") })
    if($row.Count -ne 1 -or $row[0] -notmatch 'privateRAM=([\d.]+) commit=[\d.]+ totalRAM=([\d.]+) peakTotalRAM=([\d.]+) managed=[\d.]+ t=(\d+)$'){
        throw "Missing $step"
    }
    [pscustomobject]@{Private=$Matches[1];Total=$Matches[2];Peak=$Matches[3];Time=[int]$Matches[4]}
}
foreach($pair in 0..6){
    $order=if($pair%2){1,0}else{0,1}
    foreach($index in $order){
        if(Test-Path -LiteralPath $log){
            $item=Get-Item -LiteralPath $log
            if($item.FullName -ne $log -or $item.PSIsContainer -or ($item.Attributes -band 1024) -or
                ((Get-Item -LiteralPath $folder).Attributes -band 1024)){throw 'Test path changed'}
            Remove-Item -LiteralPath $log
        }
        $start=[Diagnostics.ProcessStartInfo]::new($apps[$index],'--surface-test')
        $start.UseShellExecute=$false
        $start.CreateNoWindow=$true
        $start.WorkingDirectory=$folder
        $watch=[Diagnostics.Stopwatch]::StartNew()
        $p=[Diagnostics.Process]::Start($start)
        try{
            if(!$p.WaitForExit(30000)){throw 'Capture timeout'}
            $watch.Stop()
            if($p.ExitCode){throw "Capture failed ($($p.ExitCode))"}
        }finally{
            if(!$p.HasExited){$p.Kill();$p.WaitForExit()}
            $p.Dispose()
        }
        $lines=Get-Content -LiteralPath $log
        if($lines -notcontains 'Full frame for area selection OK' -or $lines -notcontains 'Monitor capture OK' -or
           !($lines -match '^PNG \+ JPEG OK ')){throw 'Incomplete test'}
        $bounds=Read-FrameSample $lines 'bounds'
        $frame=Read-FrameSample $lines 'fullscreen'
        $monitor=Read-FrameSample $lines 'monitor'
        $disposed=Read-FrameSample $lines 'disposed'
        [pscustomobject]@{
            Pair=$pair
            Stage=11+$index
            ElapsedMs=$watch.Elapsed.TotalMilliseconds.ToString('F3',[Globalization.CultureInfo]::InvariantCulture)
            FullFrameMs=$frame.Time-$bounds.Time
            MonitorMs=$monitor.Time-$frame.Time
            FullFramePrivateMB=$frame.Private
            FullFrameTotalMB=$frame.Total
            PeakThroughCaptureMB=$disposed.Peak
            DisposedPrivateMB=$disposed.Private
        }
        Start-Sleep -Milliseconds 300
    }
}
