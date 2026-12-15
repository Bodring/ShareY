# The legacy and native test commands recognize the same fixture, check the
# text and exit without accessing the clipboard or opening a dialog.
param(
    [Parameter(Mandatory)][string]$Previous,
    [Parameter(Mandatory)][string]$Current,
    [Parameter(Mandatory)][string]$Image
)
$ErrorActionPreference='Stop'
$old=(Resolve-Path -LiteralPath $Previous).Path
$new=(Resolve-Path -LiteralPath $Current).Path
$file=(Resolve-Path -LiteralPath $Image).Path
foreach($pair in 0..6){
    $apps=if($pair%2){@($new,$old)}else{@($old,$new)}
    foreach($app in $apps){
        $start=[Diagnostics.ProcessStartInfo]::new($app)
        $start.UseShellExecute=$false
        $start.CreateNoWindow=$true
        $start.WorkingDirectory=Split-Path -Parent $file
        foreach($item in '--ocr-test',$file,'en','Capture'){$start.ArgumentList.Add($item)}
        $peak=0L
        $watch=[Diagnostics.Stopwatch]::StartNew()
        $p=[Diagnostics.Process]::Start($start)
        try{
            while(!$p.WaitForExit(2)){
                if($watch.ElapsedMilliseconds -gt 30000){throw 'OCR timeout'}
                $p.Refresh()
                try{$peak=[Math]::Max($peak,$p.PeakWorkingSet64)}
                catch{if(!$p.HasExited){throw}}
            }
            $watch.Stop()
            if($p.ExitCode -ne 0 -or !$peak){throw "OCR failed ($($p.ExitCode))"}
            [pscustomobject]@{
                Pair=$pair
                Worker=(Split-Path $app -Leaf)
                ElapsedMs=$watch.Elapsed.TotalMilliseconds.ToString('F3',[Globalization.CultureInfo]::InvariantCulture)
                ObservedPeakWSBytes=$peak
            }
        } finally {
            if(!$p.HasExited){$p.Kill();$p.WaitForExit()}
            $p.Dispose()
        }
        Start-Sleep -Milliseconds 300
    }
}
