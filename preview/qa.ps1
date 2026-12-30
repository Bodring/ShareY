param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $Work
try {
if((Get-Content ./flavor.txt -Raw).Trim() -ne 'test'){throw 'Build the test host with -Shell -Test first'}
$app=(Resolve-Path -LiteralPath 'run/ShareY Preview.exe').Path
$target=(Resolve-Path -LiteralPath run).Path
New-Item -ItemType Directory -Path run/Data/QA,qa -Force|Out-Null
foreach($log in @('run/Data/qa-errors.txt','qa/steps.txt')){
 if(Test-Path $log){Clear-Content -LiteralPath $log}
}
$run=Start-Process -FilePath $app -WorkingDirectory $target -ArgumentList '--smoke' -WindowStyle Hidden -PassThru
$timeout=if($env:SHAREY_QA_TOOL_CYCLES -eq '1000'){1500000}elseif($env:SHAREY_QA_VIEWER_STRESS -eq '1' -or $env:SHAREY_QA_CYCLES -eq '500' -or $env:SHAREY_QA_TOOL_CYCLES -eq '300'){450000}elseif($env:SHAREY_QA_VIEWS -eq '200' -or $env:SHAREY_QA_CYCLES -eq '120'){210000}else{100000}
if(!$run.WaitForExit($timeout)){Write-Output "Timed out $($run.Id)";exit 1}
Write-Output "Exit $($run.ExitCode)"
foreach($log in @('qa/steps.txt','run/Data/qa-errors.txt')){
 if(Test-Path $log){Get-Content -LiteralPath $log|Select-Object -Last 24}
}
foreach($log in @('run/Data/qa-errors.txt')){
 if((Test-Path $log) -and (Get-Item -LiteralPath $log).Length){throw "Test errors in $log"}
}
if(Test-Path qa/steps.txt){
 $failed=Select-String -Path qa/steps.txt -Pattern '^FAIL'|Select-Object -First 1
 if($failed){throw "A UI assertion failed. $($failed.Line)"}
}
if($run.ExitCode -or !(Test-Path qa/steps.txt) -or !(Select-String -LiteralPath qa/steps.txt -Pattern '^DONE')){exit 1}
} finally {Pop-Location}
