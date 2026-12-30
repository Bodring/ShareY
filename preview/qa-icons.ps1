# QA only. Each variant is made from the test host in a new directory.
[CmdletBinding()]
param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
foreach($marker in 'flavor.txt','preview4.variant'){
 if((Get-Content -LiteralPath (Join-Path $Work $marker) -Raw).Trim() -ne 'test'){
  throw 'Only an isolated Preview 4 test host can be used'
 }
}
$busy=$null
if([Threading.Mutex]::TryOpenExisting('Local\ShareY_Preview_104_SideBySide_QA',[ref]$busy)){
 $busy.Dispose()
 throw 'Finish the current Preview 4 test first'
}
$pack=Join-Path $Work 'run\engine\Classic.syi'
$bytes=[IO.File]::ReadAllBytes($pack)
if($bytes.Length -lt 1024 -or [Text.Encoding]::ASCII.GetString($bytes,0,4) -ne 'SYI1'){throw 'Invalid test source icons'}
$planes=[BitConverter]::ToInt32($bytes,52)
if($planes -notin @(1,4)){throw 'Unexpected image format'}
$boundary=4+52+48*48*$planes
if($boundary+24 -ge $bytes.Length){throw 'Not enough icon data'}
$parent=(New-Item -ItemType Directory -Path (Join-Path $Work ('icons-'+[guid]::NewGuid().ToString('N').Substring(0,8)))).FullName
Write-Output $parent
$old=@{}
Get-ChildItem Env: |Where-Object Name -like 'SHAREY_QA_*' |ForEach-Object {$old[$_.Name]=$_.Value}
try{
 foreach($name in $old.Keys){[Environment]::SetEnvironmentVariable($name,[NullString]::Value,'Process')}
 foreach($case in 'normal','missing','corrupt','partial'){
  $folder=(New-Item -ItemType Directory -Path (Join-Path $parent $case)).FullName
  $run=(New-Item -ItemType Directory -Path "$folder\run").FullName
  Copy-Item -LiteralPath "$Work\flavor.txt","$Work\preview4.variant" -Destination $folder
  foreach($item in 'ShareY Preview.exe','ShareY Preview.exe.config','ShareY.Core.dll','Fonts','IconPacks'){
   Copy-Item -LiteralPath (Join-Path "$Work\run" $item) -Destination $run -Recurse
  }
  $engine=(New-Item -ItemType Directory -Path "$run\engine").FullName
  $source=Join-Path $engine 'Classic.syi'
  if($case -eq 'normal'){Copy-Item -LiteralPath $pack -Destination $source}
  if($case -eq 'corrupt'){[IO.File]::WriteAllBytes($source,[byte[]](9,2,7,0))}
  if($case -eq 'partial'){[IO.File]::WriteAllBytes($source,[byte[]]$bytes[0..($boundary-1)])}
  # A valid first entry followed by a truncated header checks rollback
  # of the stream offsets registered before the parse failed.
  [IO.File]::WriteAllBytes("$engine\Mono.syi",[byte[]]$bytes[0..($boundary+4)])
  $env:SHAREY_QA_ICONS=$case
  $log=Join-Path $folder 'test.log'
  try {
   & "$PSScriptRoot\qa.ps1" -Work $folder *> $log
   if($LASTEXITCODE -or (Get-Content -LiteralPath "$folder\qa\steps.txt" -Tail 1) -ne 'DONE'){throw "Failed $case"}
   if($case -eq 'missing' -and (Test-Path -LiteralPath $source)){throw 'Fallback changed the program directory'}
   Write-Output "OK $case"
  } catch {
   if(Test-Path -LiteralPath $log){Get-Content -LiteralPath $log -Tail 14}
   throw
  }
 }
}finally{
 [Environment]::SetEnvironmentVariable('SHAREY_QA_ICONS',[NullString]::Value,'Process')
 foreach($name in $old.Keys){[Environment]::SetEnvironmentVariable($name,$old[$name],'Process')}
}
Write-Output 'DONE'
