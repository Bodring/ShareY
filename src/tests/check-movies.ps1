# Verify the latest generated media without extracting any images or audio files.
param([Parameter(Mandatory)][string]$Folder,[Parameter(Mandatory)][string]$FFmpeg)
$ErrorActionPreference='Stop'
$FFmpeg=(Resolve-Path -LiteralPath $FFmpeg).Path
function Measure-Tone([string]$Path,[int]$At){
    $info=[Diagnostics.ProcessStartInfo]::new($FFmpeg,('-v error -ss '+$At+' -i "'+$Path+'" -t 0.20 -vn -ac 1 -ar 8000 -f s16le pipe:1'))
    $info.UseShellExecute=$false
    $info.CreateNoWindow=$true
    $info.RedirectStandardOutput=$true
    $p=[Diagnostics.Process]::Start($info)
    $reader=[IO.BinaryReader]::new($p.StandardOutput.BaseStream)
    try{
        $buf=$reader.ReadBytes(3200)
        $p.WaitForExit()
        if($buf.Length -ne 3200 -or $p.ExitCode){throw 'PCM read failed'}
        foreach($hz in 440,880){
            $a=$b=0.0
            for($i=0;$i -lt 1600;$i++){
                $sample=[BitConverter]::ToInt16($buf,2*$i)
                $phase=$i*[Math]::PI*2*$hz/8000
                $a+=$sample*[Math]::Cos($phase)
                $b+=$sample*[Math]::Sin($phase)
            }
            [Math]::Sqrt($a*$a+$b*$b)/800
        }
    }finally{$reader.Dispose();$p.Dispose()}
}
function Test-Streams([string]$Path,[bool]$Audio,[double]$Seconds,[string]$Codec){
    $rows=& $FFmpeg -nostdin -v error -i $Path -map 0 -c copy -f framecrc -
    if($LASTEXITCODE -or !($rows -match "^#codec_id 0: $Codec$")){throw "Unexpected video $Path"}
    if([bool]($rows -match '^#codec_id 1: aac$') -ne $Audio){throw "Unexpected audio $Path"}
    $ends=@()
    foreach($k in 0..([int]$Audio)){
        $clock=($rows -match "^#tb $k")[0].Split(' ')[-1].Split('/')
        $last=($rows -match "^$k,")[-1].Split(',')
        $ends+=([int]$last[2]+[int]$last[3])*[double]$clock[0]/[double]$clock[1]
    }
    if($Seconds -and [Math]::Abs($ends[0]-$Seconds) -gt 0.75){throw "Unexpected length $ends"}
    if($Audio -and [Math]::Abs($ends[1]-$ends[0]) -gt 0.1){throw "A/V skew $ends"}
    & $FFmpeg -nostdin -v error -xerror -i $Path -map 0 -f null -
    if($LASTEXITCODE){throw "Decode failed $Path"}
    "$Path video frames=$(($rows -match '^0,').Count) end seconds=$ends"
}
foreach($n in 0..3){
    $path=(Resolve-Path "$Folder/audio$n/result.mp4").Path
    Test-Streams $path ($n -ne 0) 60 'h264'
    if($n){
        foreach($time in 2,32,59){
            $tones=Measure-Tone $path $time
            if(($tones[0] -gt 1000) -ne [bool]($n -band 1) -or ($tones[1] -gt 1000) -ne [bool]($n -band 2)){throw "Missing or unexpected tone $n $time $tones"}
        }
    }
}
Test-Streams "$Folder/audio4/result.mp4" $false 4 'hevc'
Test-Streams "$Folder/audio3/result-clip.mp4" $true 2 'h264'
$recovered=Get-ChildItem -LiteralPath "$Folder/audio4/movies" -Filter 'Recovered-*.mp4' -Recurse
if(!$recovered){throw 'Missing recovered file'}
Test-Streams $recovered[0].FullName $false 0 'h264'
$gifs=Get-ChildItem -LiteralPath "$Folder/basic" -Filter '*.gif' -Recurse
if(!$gifs){throw 'Missing GIF'}
foreach($gif in $gifs){Test-Streams $gif.FullName $false 0 'gif'}
'Decoded through last frames. Both tones verified before and after pause. GIF silent.'
