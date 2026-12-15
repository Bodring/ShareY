# Run the synthetic export in one new folder. Keep the last set for inspection.
param([Parameter(Mandatory)][string]$Previous,[Parameter(Mandatory)][string]$Current,
      [Parameter(Mandatory)][string]$TestFolder)
$ErrorActionPreference='Stop'
$apps=@((Resolve-Path -LiteralPath "$Previous\LiteCapture.exe").Path,
        (Resolve-Path -LiteralPath "$Current\LiteCapture.exe").Path)
$folder=(New-Item -ItemType Directory -Path $TestFolder).FullName
$results=@()
foreach($pair in 0..6){
    $order=if($pair%2){1,0}else{0,1}
    foreach($index in $order){
        foreach($file in $results){
            $item=Get-Item -LiteralPath $file.FullName -Force
            if(!$item.FullName.StartsWith("$folder\") -or $item.PSIsContainer -or ($item.Attributes -band 1024)){
                throw 'Unexpected file'
            }
            for($d=$item.Directory;$d.FullName -ne $folder;$d=$d.Parent){
                if(!$d -or ($d.Attributes -band 1024)){throw 'Unexpected directory'}
            }
            if((Get-Item -LiteralPath $folder).Attributes -band 1024){throw 'Test folder changed'}
            Remove-Item -LiteralPath $item.FullName
        }
        $start=[Diagnostics.ProcessStartInfo]::new($apps[$index],'--export-test')
        $start.UseShellExecute=$false
        $start.CreateNoWindow=$true
        $start.WorkingDirectory=$folder
        $peak=0L
        $watch=[Diagnostics.Stopwatch]::StartNew()
        $p=[Diagnostics.Process]::Start($start)
        try{
            while(!$p.WaitForExit(2)){
                if($watch.ElapsedMilliseconds -gt 30000){throw 'Export timeout'}
                $p.Refresh()
                try{$peak=[Math]::Max($peak,$p.PeakWorkingSet64)}
                catch{if(!$p.HasExited){throw}}
            }
            $watch.Stop()
            if($p.ExitCode -or !$peak){throw "Export failed ($($p.ExitCode))"}
        }finally{
            if(!$p.HasExited){$p.Kill();$p.WaitForExit()}
            $p.Dispose()
        }
        $results=@(Get-ChildItem -LiteralPath $folder -Recurse -File -Force)
        if($results.Count -ne 4){throw 'Unexpected output count'}
        foreach($file in $results){
            if($file.Name -cnotmatch '^(engine-test\.log|(PNG|Synthetic)_[A-Za-z0-9]{10}\.png|JPEG_[A-Za-z0-9]{10}\.jpg)$'){
                throw 'Unexpected output name'
            }
        }
        [pscustomobject]@{
            Pair=$pair
            Stage=10+$index
            ElapsedMs=$watch.Elapsed.TotalMilliseconds.ToString('F3',[Globalization.CultureInfo]::InvariantCulture)
            ObservedPeakWSBytes=$peak
            PNGBytes=($results|Where-Object Name -like 'Synthetic_*').Length
        }
        Start-Sleep -Milliseconds 300
    }
}
