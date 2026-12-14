# Compare stage 10 and 11 format previews. Pass paths to the two engine folders.
param([Parameter(Mandatory)][string]$Previous,[Parameter(Mandatory)][string]$Current)
$ErrorActionPreference='Stop'
$old=(Resolve-Path -LiteralPath (Join-Path $Previous 'LiteCapture.exe')).Path
$new=(Resolve-Path -LiteralPath (Join-Path $Current 'GalleryWorker.exe')).Path
if((Get-FileHash "$Previous\Example.jpg").Hash -ne (Get-FileHash "$Current\Example.jpg").Hash){
    throw 'Preview images differ'
}
foreach($pair in 0..6){
    $apps=if($pair%2){@($new,$old)}else{@($old,$new)}
    foreach($app in $apps){
        $map=[IO.MemoryMappedFiles.MemoryMappedFile]::CreateNew([NullString]::Value,16+2*336*144*4,
            [IO.MemoryMappedFiles.MemoryMappedFileAccess]::ReadWrite,
            [IO.MemoryMappedFiles.MemoryMappedFileOptions]::None,[IO.HandleInheritability]::Inheritable)
        $view=$map.CreateViewAccessor()
        $p=$null
        try {
            $handle=$map.SafeMemoryMappedFileHandle.DangerousGetHandle().ToInt64()
            $start=[Diagnostics.ProcessStartInfo]::new($app,"--format-preview $handle 0 90 1 2048 200 1 0")
            $start.UseShellExecute=$false
            $start.RedirectStandardInput=$true
            $start.CreateNoWindow=$true
            $start.WorkingDirectory=Split-Path $app -Parent
            $peak=0L
            $watch=[Diagnostics.Stopwatch]::StartNew()
            $p=[Diagnostics.Process]::Start($start)
            while(!$p.WaitForExit(2)){
                if($watch.ElapsedMilliseconds -gt 30000){throw 'Preview timeout'}
                $p.Refresh()
                try{$peak=[Math]::Max($peak,$p.PeakWorkingSet64)}
                catch{if(!$p.HasExited){throw}}
            }
            $watch.Stop()
            if($p.ExitCode -or !$peak -or $view.ReadInt32(0) -lt 50 -or $view.ReadInt32(4) -ne 0 -or
               $view.ReadInt32(8) -ne 672 -or $view.ReadInt32(12) -ne 288){
                throw "Preview failed ($app, exit $($p.ExitCode))"
            }
            [pscustomobject]@{
                Pair=$pair
                Worker=(Split-Path $app -Leaf)
                ElapsedMs=$watch.Elapsed.TotalMilliseconds.ToString('F3',[Globalization.CultureInfo]::InvariantCulture)
                ObservedPeakWSBytes=$peak
                PNGBytes=$view.ReadInt32(0)
            }
        } finally {
            if($p){
                if(!$p.HasExited){$p.Kill();$p.WaitForExit()}
                $p.Dispose()
            }
            $view.Dispose()
            $map.Dispose()
        }
        Start-Sleep -Milliseconds 300
    }
}
