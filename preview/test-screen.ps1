param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
if((Get-Content -LiteralPath "$Work\flavor.txt" -Raw).Trim() -ne 'test'){throw 'Test build required'}
$lab=New-Item -ItemType Directory -Path "$Work\compat\screen-$([guid]::NewGuid().ToString('N').Substring(0,8))"
$test="$Work\run\src\tests\screen-capture.cpp"
if(!(Select-String -LiteralPath $test -SimpleMatch 'No desktop capture')){throw 'Expected synthetic camera fixture'}
$bin="$lab\screen.exe"
clang++ -std=c++17 -O2 -static -Wall -Wextra $test -luser32 -lgdi32 -o $bin
if($LASTEXITCODE){throw 'Synthetic camera build failed'}
New-Item -ItemType Directory -Path "$Work/qa" -Force | Out-Null
& $bin | Tee-Object -FilePath "$Work\qa\screen.log"
if($LASTEXITCODE){throw 'Synthetic camera test failed'}
foreach($file in @('CaptureSound.wav','ActionCompletedSound.wav')){
    $path=Join-Path $Work "run\engine\sounds\$file"
    $bytes=[IO.File]::ReadAllBytes($path)
    if([Text.Encoding]::ASCII.GetString($bytes,0,4) -ne 'RIFF' -or [Text.Encoding]::ASCII.GetString($bytes,8,4) -ne 'WAVE' -or
       [BitConverter]::ToUInt32($bytes,4)+8 -ne $bytes.Length){throw 'Invalid WAV'}
    $p=12;$payload=0;$rate=0
    while($p+8 -le $bytes.Length){
        $key=[Text.Encoding]::ASCII.GetString($bytes,$p,4)
        $len=[BitConverter]::ToUInt32($bytes,$p+4)
        if($p+8+$len -gt $bytes.Length){throw 'Audio truncated'}
        if($key -eq 'fmt ' -and $len -ge 16){$rate=[BitConverter]::ToUInt32($bytes,$p+16)}
        if($key -eq 'data'){$payload=$len}
        $p+=8+$len+($len%2)
    }
    if($rate -eq 0 -or $payload -lt 100){throw 'Sound has no samples'}
    Write-Output "S11-03 $file $([math]::Round($payload*1000/$rate)) ms, RIFF/WAVE structure and length OK (no playback)"
}
