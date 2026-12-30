param([Parameter(Mandatory)][string]$Work)
$ErrorActionPreference='Stop'
$work=(Resolve-Path -LiteralPath $Work).Path
if((Get-Content -LiteralPath "$work/flavor.txt" -Raw).Trim() -notin 'test','release'){
    throw 'Use a trusted build.ps1 test or release directory'
}
$compiler=Get-ChildItem "$env:ProgramFiles/dotnet/sdk/10.*/Roslyn/bincore/csc.dll" | Select-Object -Last 1
$fx="$env:WINDIR/Microsoft.NET/Framework64/v4.0.30319"
$refs='mscorlib','System','System.Core','System.Drawing' | ForEach-Object {"/r:$fx/$_.dll"}
$patterns=(Resolve-Path "$PSScriptRoot/../src/tests/QRPatterns.h").Path
$lab=(New-Item -ItemType Directory -Path "$work/qr-$([Guid]::NewGuid().ToString('N'))").FullName
New-Item -ItemType Directory -Path "$lab/engine" | Out-Null
foreach($file in 'ShareY Preview.exe','ShareY.Core.dll','engine/GalleryWorker.exe','engine/ImageExport.dll'){
    Copy-Item -LiteralPath "$work/run/$file" -Destination "$lab/$file"
}
dotnet $compiler.FullName /nologo /langversion:latest /noconfig /nostdlib /platform:x64 /optimize+ "/out:$lab/QrBench.exe" @refs "$PSScriptRoot/QrBench.cs"
if($LASTEXITCODE){throw 'QR benchmark build failed'}
Push-Location -LiteralPath $lab
try{
    ./QrBench.exe $patterns | Tee-Object -FilePath samples.csv
    if($LASTEXITCODE){throw 'QR benchmark failed'}
    Write-Output "Results in $lab/samples.csv"
}finally{Pop-Location}
