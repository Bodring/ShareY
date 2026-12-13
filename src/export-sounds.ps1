param(
  [string] $Library=(Join-Path $env:ProgramFiles 'ShareX\ShareX.dll'),
  [string] $Destination=(Join-Path (Split-Path $PSScriptRoot) 'engine\sounds')
)
$ErrorActionPreference='Stop'
# Build-time extraction only. There is no dependency on ShareX.dll at runtime.
$assembly=[reflection.assembly]::LoadFrom((Resolve-Path $Library).Path)
$stream=$assembly.GetManifestResourceStream('ShareX.Properties.Resources.resources')
if(!$stream){throw 'ShareX.Properties.Resources.resources not found'}
$reader=[System.Resources.ResourceReader]::new($stream)
try {
    [void](New-Item -ItemType Directory -Path $Destination -Force)
    foreach($key in 'CaptureSound','ActionCompletedSound'){
        [string]$kind=''
        [byte[]]$data=$null
        $reader.GetResourceData($key,[ref]$kind,[ref]$data)
        if($kind -ne 'ResourceTypeCode.Stream' -or
            $data.Length -lt 48 -or
            [BitConverter]::ToUInt32($data,0) -ne ($data.Length-4) -or
            [Text.Encoding]::ASCII.GetString($data,4,4) -ne 'RIFF' -or
            [Text.Encoding]::ASCII.GetString($data,12,4) -ne 'WAVE' -or
            [BitConverter]::ToUInt32($data,8) -ne ($data.Length-12)){
            throw "Unexpected resource data for $key"
        }
        $path=Join-Path $Destination "$key.wav"
        $out=[IO.File]::Create($path)
        try{$out.Write($data,4,$data.Length-4)} finally{$out.Dispose()}
    }
} finally {$reader.Dispose();$stream.Dispose()}
