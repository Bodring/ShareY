param([ValidateSet('Lookup','Click','Enter','Tree')][string]$Mode='Lookup',[ValidateRange(1,12)][int]$Groups=8,
 [string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$work=(Resolve-Path -LiteralPath $Work).Path
if((Get-Content -LiteralPath "$work/flavor.txt" -Raw).Trim() -ne "test"){throw 'Use build.ps1 -Test -Shell'}
if($Mode -eq 'Tree'){
 & clang++ -std=c++17 -O2 "$PSScriptRoot/ProbeAccess.cpp" -o "$work/ProbeAccess.exe" -lole32 -loleaut32 -luuid -luser32 -static
 if($LASTEXITCODE){throw 'Native inspection build failed'}
}
$target=Join-Path $work 'run'
$env:SHAREY_QA_ACCESS_PROBE='1'
$client=(Get-Process -Id $PID).Path
$hostApp=Start-Process -FilePath "$target/ShareY Preview.exe" -WorkingDirectory $target -ArgumentList '--smoke' -WindowStyle Hidden -PassThru
$signal=Join-Path $work "qa/access-$($hostApp.Id)"
try{
 $watch=[Diagnostics.Stopwatch]::StartNew()
 while(!(Test-Path -LiteralPath "$signal.hwnd")){
  if($hostApp.HasExited -or $watch.ElapsedMilliseconds -gt 30000){throw 'Test monitor failed'}
  Start-Sleep -Milliseconds 100
 }
 $window=[long](Get-Content -LiteralPath "$signal.hwnd" -Raw)
 $extra=@()
 if($Mode -eq 'Tree'){$extra+='-CheckTree'}
 if($Mode -eq 'Lookup'){$extra+='-LookupOnly'}
 if($Mode -eq 'Enter'){$extra+='-UseEnter'}
 for($index=1;$index -le $Groups;$index++){
  & $client -NoProfile -File "$PSScriptRoot/qa-appearance.ps1" -Window $window -OwnerId $hostApp.Id -CopyRoot $target -Viewer -StressGroup -Probe @extra
  if($LASTEXITCODE){throw "External client failed in group $index"}
  if($Mode -eq 'Tree'){Write-Output "Native MSAA and UIA verified"}else{Write-Output "$Mode $($index*25)"}
 }
}finally{
 if(Test-Path -LiteralPath "$signal.hwnd"){[IO.File]::WriteAllText("$signal.done",'done')}
 if(!$hostApp.WaitForExit(30000)){throw 'Timeout'}
 Get-Content "$work/qa/steps.txt" -Tail 4
}
if($hostApp.ExitCode -or (Get-Content "$work/qa/steps.txt" -Tail 1) -ne 'DONE'){throw 'Access test failed'}
