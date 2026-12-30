# Windows with the English OCR language installed. Recycling is opt-in.
param([switch]$RecycleFixture)
$ErrorActionPreference='Stop'
$src=Split-Path -Parent $PSScriptRoot
$repo=Split-Path -Parent $src
$folder=New-Item -ItemType Directory -Path (Join-Path (Split-Path -Parent $repo) ("GalleryJobs-"+[Guid]::NewGuid().ToString("N").Substring(0,10)))
$bin=Join-Path $repo ($folder.Name+'.exe')
Push-Location $folder.FullName
try {
    Write-Output $folder.FullName
    clang -std=c17 -O2 -Wall -Wextra -Werror -municode "$PSScriptRoot/gallery-jobs.c" "$src/tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $bin
    if($LASTEXITCODE){throw 'Gallery job fixture compilation failed'}
    New-Item -ItemType Directory -Path shots,shots-extra,copies,tray-test-profile|Out-Null
    Add-Type -AssemblyName System.Drawing
    $image=[Drawing.Bitmap]::new(1440,400)
    $graphics=[Drawing.Graphics]::FromImage($image)
    $font=[Drawing.Font]::new("Arial",72)
    try {
        $graphics.Clear([Drawing.Color]::White)
        $graphics.DrawString("ShareY Capture",$font,[Drawing.Brushes]::Black,80,100)
        $image.Save("$folder\shots\fixture.png",[Drawing.Imaging.ImageFormat]::Png)
    } finally {$graphics.Dispose();$font.Dispose();$image.Dispose()}
    Copy-Item shots/fixture.png shots-extra/fixture.png
    Copy-Item shots/fixture.png shots/movie.mp4
    $hash=(Get-FileHash shots/fixture.png).Hash
    $options=@()
    if($RecycleFixture){$options+='--recycle-fixture'}
    & $bin @options
    if($LASTEXITCODE){throw "Gallery jobs failed ($LASTEXITCODE)"}
    if((Get-FileHash shots/fixture.png).Hash -ne $hash){throw 'Original modified'}
    foreach($suffix in '',' (2)'){
        foreach($pair in @(@('720','png',720,200),@('1920','jpg',1440,400))){
            $file="$folder\copies\fixture-$($pair[0])$suffix.$($pair[1])"
            $copy=[Drawing.Image]::FromFile($file)
            try{
                if($copy.Width -ne $pair[2] -or $copy.Height -ne $pair[3]){throw 'Wrong dimensions'}
            }finally{$copy.Dispose()}
        }
    }
    if(@(Get-ChildItem copies -Force).Count -ne 4){throw 'Unexpected copies'}
    if(Get-ChildItem tray-test-profile -Force|Where-Object Name -notin 'captures-v1.bin','captures-v1.sha256','gallery-v1.txt','settings.ini','recent-files.txt'){throw 'Unexpected index'}
    'Original hash, dimensions, name collisions and profile contents OK'
} finally {
    Pop-Location
    if(Test-Path -LiteralPath $bin){Move-Item -LiteralPath $bin -Destination $folder.FullName}
}
