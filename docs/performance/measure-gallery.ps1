# Compare the previous managed worker with the standalone native one.
# Use shots/fixture.png produced by src/tests/gallery-jobs.ps1.
param(
    [Parameter(Mandatory)][string]$Previous,
    [Parameter(Mandatory)][string]$Current,
    [Parameter(Mandatory)][string]$FixtureFolder
)
$ErrorActionPreference='Stop'
$fixture=(Resolve-Path -LiteralPath $FixtureFolder).Path
$old=(Resolve-Path -LiteralPath $Previous).Path
$new=(Resolve-Path -LiteralPath $Current).Path
if(!(Test-Path -LiteralPath "$fixture\shots\fixture.png" -PathType Leaf)){throw 'Missing fixture'}
if("$fixture\shots\fixture.png".Length -ge 260){throw 'Fixture path too long'}

function Invoke-GalleryProbe($exe){
 $send=[IO.Pipes.AnonymousPipeServerStream]::new('Out','Inheritable')
 $reply=[IO.Pipes.AnonymousPipeServerStream]::new('In','Inheritable')
 $s=[Diagnostics.ProcessStartInfo]::new($exe,"--gallery-job $($send.GetClientHandleAsString()) $($reply.GetClientHandleAsString()) en")
 $s.UseShellExecute=$false;$s.CreateNoWindow=$true;$s.RedirectStandardInput=$true
 $s.WorkingDirectory=$fixture
 $packet=[byte[]]::new(1044)
 # A zero limit selects OCR.
 [Text.Encoding]::Unicode.GetBytes("$fixture\shots\fixture.png").CopyTo($packet,4)
 [Text.Encoding]::Unicode.GetBytes('Capture').CopyTo($packet,524)
 $clock=[Diagnostics.Stopwatch]::StartNew()
 $p=[Diagnostics.Process]::Start($s)
 try{
  $send.DisposeLocalCopyOfClientHandle();$reply.DisposeLocalCopyOfClientHandle()
  $send.Write($packet,0,$packet.Length)
  $buf=[byte[]]::new(1);$task=$reply.ReadAsync($buf,0,1)
  if(!$task.Wait(10000)){throw 'timeout'}
  $ms=$clock.Elapsed.TotalMilliseconds
  if(!$task.Result){$null=$p.WaitForExit(300);throw "worker closed $($p.ExitCode)"}
  $p.Refresh()
  [pscustomobject]@{Worker=(Split-Path $exe -Leaf);Limit=0;Result=$buf[0];Ms=[math]::Round($ms,2).ToString([Globalization.CultureInfo]::InvariantCulture);WorkingSet=$p.WorkingSet64;PrivateBytes=$p.PrivateMemorySize64;PeakWorkingSet=$p.PeakWorkingSet64}
 }finally{
  $send.Dispose();$reply.Dispose()
  if(!$p.WaitForExit(1500)){$p.Kill()}
  $p.Dispose()
 }
}

foreach($pair in 0..6){
    $apps=if($pair%2){@($new,$old)}else{@($old,$new)}
    foreach($app in $apps){
        $r=Invoke-GalleryProbe $app
        if($r.Result -ne 1){throw "Unexpected OCR result from $($r.Worker)"}
        $r|Add-Member -NotePropertyName Pair -NotePropertyValue $pair -PassThru
        Start-Sleep -Milliseconds 200
    }
}
