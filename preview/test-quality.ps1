param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
if((Get-Content "$Work\flavor.txt" -Raw).Trim() -ne 'test'){throw 'Test build required'}
$app=Join-Path $Work run
$src=Join-Path $app src
$temp=New-Item -ItemType Directory -Path (Join-Path $Work ('quality-'+[Guid]::NewGuid().ToString('N').Substring(0,8)))
$engine=Join-Path $app 'engine\LiteCapture.exe'
$encoder=Join-Path $app 'engine\ffmpeg.exe'
$test=Join-Path $temp 'quality-test.exe'
clang -std=c17 -O2 -Wall -Wextra -Wno-unused-function -I $src -municode "$PSScriptRoot\QualityTest.c" "$src\tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $test
if($LASTEXITCODE){throw 'Could not compile the recording test'}
Push-Location -LiteralPath $temp.FullName
try{
 & $test $engine | Tee-Object -FilePath "$temp\checks.txt"
 if($LASTEXITCODE){throw "Encoder checks failed at $temp"}
 $media=@(Get-ChildItem -LiteralPath $temp -File|Where-Object {$_.Extension -in '.mp4','.gif'})
 if($media.Count -ne 27){throw 'Expected 27 outputs'}
 foreach($file in $media){
    $codec=$file.Name.Split('-')[0]
    & $encoder -nostdin -hide_banner -v info -xerror -c:v $codec -i $file.FullName -f null - 2> "$temp\$($file.Name).log"
    if($LASTEXITCODE -or !(Select-String -LiteralPath "$temp\$($file.Name).log" -Pattern '192x108.*25 fps')){throw "Unexpected result $($file.Name) in $temp"}
 }
 Write-Output "Decoded 27 generated clips with matching decoders at 192x108 and 25 fps. $temp"
}finally{Pop-Location}
