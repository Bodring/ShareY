param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$app=Join-Path $Work run
$temp=New-Item -ItemType Directory -Path (Join-Path $Work ('synthetic-'+[Guid]::NewGuid().ToString('N').Substring(0,8)))
$test=Join-Path $temp 'movie-test.exe'
$engine=Join-Path $app 'engine\LiteCapture.exe'
$encoder=Join-Path $app 'engine\ffmpeg.exe'
$audio=Join-Path $temp 'audio-stop.exe'
clang -std=c17 -O2 -Wall -Wextra -Werror -fstack-protector-strong -mguard=cf "-I$app/src" "$PSScriptRoot/AudioStopTest.c" -o $audio -lole32 -luuid
if($LASTEXITCODE){throw 'Audio clock test compile failed'}
& $audio
if($LASTEXITCODE){throw 'Audio cutoff failed'}
clang -std=c17 -O2 -Wall -Wextra -municode "$app\src\tests\movie.c" "$app\src\tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $test
if($LASTEXITCODE){throw 'Movie test compile failed'}
foreach($case in 0..4){
 $workdir=New-Item -ItemType Directory -Path (Join-Path $temp "case-$case")
 Push-Location -LiteralPath $workdir.FullName
 try {
   & $test $engine $case 1 | Tee-Object -FilePath "$workdir\checks.txt"
   if($LASTEXITCODE){throw "Movie test $case failed"}
   & $encoder -v error -xerror -nostdin -i result.mp4 -f null -
   if($LASTEXITCODE){throw "Result $case could not be decoded"}
 }finally{Pop-Location}
}
Write-Output "All five synthetic files decoded. $temp"
