param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test",
      [string]$Python="python")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
if((Get-Content -LiteralPath "$Work\flavor.txt" -Raw).Trim() -ne "test"){throw "Build -Test -Shell first"}
$kit=(Resolve-Path -LiteralPath "$PSScriptRoot\..\developer-kit").Path
$dev=Join-Path $kit 'sharey-dev.py'
$lab=Join-Path (Split-Path -Parent $Work) ("lab-"+[guid]::NewGuid().ToString('N').Substring(0,8))
$target=Join-Path $lab 'run'
New-Item -ItemType Directory -Path $target | Out-Null
Copy-Item -LiteralPath "$Work\flavor.txt" -Destination $lab
# This test covers the command host, layout and a standalone tool only.
# No capture / media job is issued. Avoid a second full copy of the
# recording engine and its runtimes for every edit to a module.
foreach($item in @('ShareY Preview.exe','ShareY Preview.exe.config','ShareY.Core.dll','Fonts','IconPacks')){
 Copy-Item -LiteralPath "$Work\run\$item" -Destination $target -Recurse
}
# Icon packs are read from engine even when the media workers stay unloaded.
$icons=Join-Path $target 'engine'
New-Item -ItemType Directory -Path $icons|Out-Null
foreach($name in @('Classic','HackerNoon','Mono','Optics','Pixelarticons','Retro16')){
 Copy-Item -LiteralPath "$Work\run\engine\$name.syi" -Destination $icons
}
function Invoke-ShareYKit {
 & $Python $dev @args
 if($LASTEXITCODE){throw "Kit operation failed"}
}
Write-Output $lab
if($env:SHAREY_QA_TOOL_CYCLES -in @('100','300','1000')){
 # Long loops use the same sample and API with an invisible non-activating test window.
 $labkit=Join-Path $lab 'kit'
 New-Item -ItemType Directory -Path $labkit|Out-Null
 Copy-Item -LiteralPath "$kit/Tool.manifest","$kit/sharey-dev.py" -Destination $labkit
 $hostSource=Get-Content -LiteralPath "$kit/ToolHost.cs" -Raw
 if(!$hostSource.Contains('new Form()')){throw 'Review module fixture'}
 $hostSource=$hostSource.Replace('new Form()', 'new LabWindow()')+@"
internal sealed class LabWindow : Form {
    internal LabWindow(){Opacity=0;}
    protected override bool ShowWithoutActivation {get{return true;}}
    protected override CreateParams CreateParams {
        get {var p=base.CreateParams;p.ExStyle=(p.ExStyle&~0x40000)|0x08000080;return p;}
    }
}
"@
 Set-Content -LiteralPath "$labkit/ToolHost.cs" -Value $hostSource -Encoding utf8
 $dev=Join-Path $labkit 'sharey-dev.py'
}
Invoke-ShareYKit build "$kit\example" "$lab\text-stats.zip"
Invoke-ShareYKit add-local "$lab\text-stats.zip" --trust-local --app $target
Invoke-ShareYKit check-layout --app $target "$kit/layouts/review.ini"
Invoke-ShareYKit apply-layout --app $target "$kit/layouts/review.ini" --backup "$lab/factory.ini"
if(Test-Path -LiteralPath "$target/Data"){throw 'Applying a preset created a user profile'}
Invoke-ShareYKit layout --app $target --quick 'tool.text-stats,ocr,qr,repeat' --sidebar 'label,gallery,record,picker,tool.text-stats' --frame M2 --density compact --sections 'settings,look,-browser,region'
Invoke-ShareYKit export-layout --app $target "$lab/preset.ini"
Invoke-ShareYKit layout --app $target --reset
Invoke-ShareYKit apply-layout --app $target "$lab/preset.ini" --backup "$lab/before.ini"
Invoke-ShareYKit inspect --app $target
$previous=$env:SHAREY_QA_TOOL_SHA
try {
 $env:SHAREY_QA_TOOL_SHA=(Get-FileHash -LiteralPath "$target\Modules\text-stats\tool.exe" -Algorithm SHA256).Hash
 & "$PSScriptRoot\qa.ps1" -Work $lab
 if($LASTEXITCODE){throw 'Module UI checks failed'}
} finally {
 $env:SHAREY_QA_TOOL_SHA=$previous
}
