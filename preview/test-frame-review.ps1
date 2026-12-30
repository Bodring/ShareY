# Verifies the external comparison tool on copies of an M1 fixture group.
[CmdletBinding()]
param(
 [string]$Reference="$PSScriptRoot\..\..\outputs\ShareY\Preview-1.0.0-4\Update-2\frames",
 [string]$Compare="$PSScriptRoot\compare-frames.ps1"
)
$ErrorActionPreference='Stop'
$base=(Resolve-Path -LiteralPath $Reference).Path
$group='frames-M1-Narrowest'
$src=Join-Path $base $group
if(!(Test-Path -LiteralPath "$src\steps.txt" -PathType Leaf)){throw 'Choose an M1 reference with the narrowest display group'}
$folder=Join-Path $PSScriptRoot '..\..\work\sharey-four\test'
if((Get-Content -LiteralPath "$folder\flavor.txt" -Raw).Trim() -ne 'test'){throw 'Prepare the test tree'}
$lab=(New-Item -ItemType Directory -Path (Join-Path $folder ('compare test ('+[guid]::NewGuid().ToString('N').Substring(0,8)+')'))).FullName
$out=Join-Path $lab 'result'
$run=(New-Item -ItemType Directory -Path (Join-Path $lab $group)).FullName
$target=Join-Path $run 'M1-798-look.png'
$steps=Join-Path $run 'steps.txt'
$original=Join-Path $src 'M1-798-look.png'
$notes=Get-Content -LiteralPath "$src\steps.txt" -Raw -Encoding UTF8
function Confirm-FrameError([string]$ErrorPattern){
 try{
  & $Compare -Current $lab -Reference $base -Output $out -FailOnChange
  throw 'The tool accepted bad test data'
 }catch{
  if($_.Exception.Message -notlike $ErrorPattern){throw}
  Write-Output "OK reject $ErrorPattern"
 }
}
Get-ChildItem -LiteralPath $src -File | Where-Object {$_.Name -ne 'M1-798-look.png'} | ForEach-Object {Copy-Item -LiteralPath $_.FullName -Destination $run}
Confirm-FrameError 'Incomplete frame group *'
[IO.File]::WriteAllBytes($target,(New-Object byte[] 64))
Confirm-FrameError 'Expected PNG *'
Copy-Item -LiteralPath "$src\M1-610-look.png" -Destination $target -Force
Confirm-FrameError 'Size mismatch *'
Copy-Item -LiteralPath $original -Destination $target -Force
Set-Content -LiteralPath $steps -Encoding UTF8 -Value ($notes.TrimEnd() -replace '(?m)^Screen Narrowest \d+ DPI','Screen Narrowest 325 DPI')
Confirm-FrameError 'DPI mismatch *'
Set-Content -LiteralPath $steps -Encoding UTF8 -Value ($notes.TrimEnd() -replace 'DONE$','FAIL')
Confirm-FrameError 'Incomplete frame group *'
Copy-Item -LiteralPath "$src\steps.txt" -Destination $steps -Force
if(Test-Path -LiteralPath $out){throw 'Invalid input left a report behind'}
# One same-sized but different page.
Copy-Item -LiteralPath "$src\M1-798-video.png" -Destination $target -Force
Confirm-FrameError '1 frames differ'
$data=Import-Csv -LiteralPath "$out\Pixels.csv" -Delimiter ';'
$changed=@($data | Where-Object {[int]$_.Pixels -gt 0})
if($data.Count -ne 18 -or $changed.Count -ne 1 -or $changed[0].Page -ne 'look' -or !(Test-Path -LiteralPath (Join-Path $out $changed[0].Map) -PathType Leaf)){
 throw 'Bad changed pixel report'
}
Confirm-FrameError 'Use a new output directory*'
$report=[IO.File]::ReadAllText("$out\Changes.md")
$links=[regex]::Matches($report,'\]\(([^)]+)\)')
if($links.Count -ne 4){throw 'Missing links'}
foreach($link in $links){
 $url=$link.Groups[1].Value
 if([IO.Path]::IsPathRooted($url) -or !(Test-Path -LiteralPath (Join-Path $out ([uri]::UnescapeDataString($url))) -PathType Leaf)){throw "Bad link $url"}
}
Copy-Item -LiteralPath $original -Destination $target -Force
& $Compare -Current $lab -Reference $base -FailOnChange -Output "$lab\matching"
Write-Output 'OK 18 equal inputs, changed page, masks, links and strict result'
Write-Output 'DONE'
