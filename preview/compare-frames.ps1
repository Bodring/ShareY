# Runs in PowerShell, outside the app. Reads trusted local QA captures only.
[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$Reference,
 [Parameter(Mandatory=$true)][string]$Current,
 [string]$Output,
 [ValidateRange(0,254)][int]$Tolerance=0,
 [switch]$FailOnChange
)
$ErrorActionPreference='Stop'
function Get-ShareYReviewFolder([string]$Dir) {
 $folder=Get-Item -LiteralPath $Dir -Force
 if(!$folder.PSIsContainer -or $folder.PSProvider.Name -ne 'FileSystem' -or $folder.FullName.StartsWith('\\') -or
    ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Expected a local frame check folder'}
 return $folder.FullName
}
function Get-ShareYFrameDpi([string]$Dir,[string]$Layout,[string]$Screen){
 $log=Join-Path $Dir 'steps.txt'
 if((Get-Item -LiteralPath $log -Force).Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Redirected log $Dir"}
 $lines=Get-Content -LiteralPath $log -Encoding UTF8
 $info=@($lines -cmatch "^Screen $Screen ([0-9]{2,3}) DPI, frame $Layout$")
 if($lines[-1] -ne 'DONE' -or ($lines -match '^FAIL') -or $info.Count -ne 1 -or
    @($lines -match '^OK Frame matches current surface ').Count -ne 18 -or
    @(Get-ChildItem -LiteralPath $Dir -Filter '*.png' -File -Force).Count -ne 18){throw "Incomplete frame group $Dir"}
 return [int]($info[0].Split(' ')[2])
}
function Test-ShareYFrameInput([string]$File) {
 $item=Get-Item -LiteralPath $File -Force
 if($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
    $item.Length -lt 33 -or $item.Length -gt 33554432){throw "Invalid frame $File"}
 $s=[IO.File]::OpenRead($File)
 try{
  $b=New-Object byte[] 24
  if($s.Read($b,0,24) -ne 24 -or [BitConverter]::ToString($b,0,16) -ne '89-50-4E-47-0D-0A-1A-0A-00-00-00-0D-49-48-44-52'){throw "Expected PNG $File"}
  [Array]::Reverse($b,16,4)
  [Array]::Reverse($b,20,4)
  $w=[BitConverter]::ToUInt32($b,16)
  $h=[BitConverter]::ToUInt32($b,20)
  if($w -lt 1 -or $h -lt 1 -or $w -gt 6000 -or $h -gt 4500 -or [long]$w * $h -gt 16000000){throw "Invalid image dimensions $File"}
  return [Drawing.Size]::new($w,$h)
 }finally{$s.Dispose()}
}
Add-Type -AssemblyName System.Drawing
if(!('ShareY.Review.PixelCountV1' -as [type])){
 $libs=@(@([Drawing.Bitmap].Assembly.Location,[Drawing.Rectangle].Assembly.Location) | Select-Object -Unique)
 if($PSVersionTable.PSEdition -eq 'Core'){
  $libs+=@("$PSHOME\System.Private.Windows.Core.dll","$PSHOME\System.Private.Windows.GdiPlus.dll","$PSHOME\System.Windows.Extensions.dll")|Where-Object {Test-Path -LiteralPath $_}
 }
 Add-Type -ReferencedAssemblies $libs -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
namespace ShareY.Review {
 public sealed class PixelCountV1 {
  public int Count;
  public Rectangle Area;
  static bool Different(int a,int b,int tolerance){
   if(a==b) return false;
   if(tolerance==0)return true;
   for(int n=0;n<32;n+=8)if(Math.Abs(((a>>n)&255)-((b>>n)&255))>tolerance)return true;
   return false;
  }
  public PixelCountV1(string original,string revised,string mask,int tolerance){
   using(var a=new Bitmap(original))
   using(var b=new Bitmap(revised)){
    int w=a.Width,h=a.Height,minX=w,minY=h,maxX=-1,maxY=-1;
    if(a.Size!=b.Size || a.RawFormat.Guid!=ImageFormat.Png.Guid || b.RawFormat.Guid!=ImageFormat.Png.Guid)
       throw new ArgumentException("Mismatched PNG inputs");
    int[] left=new int[w],right=new int[w],line=new int[w];
    var box=new Rectangle(0,0,w,h);
    var format=PixelFormat.Format32bppArgb;
    using(var output=new Bitmap(w,h,format)){
     var src=a.LockBits(box,ImageLockMode.ReadOnly,format);
     var dst=b.LockBits(box,ImageLockMode.ReadOnly,format);
     var map=output.LockBits(box,ImageLockMode.WriteOnly,format);
     try{
      for(int y=0;y<h;y++){
       Marshal.Copy(IntPtr.Add(src.Scan0,src.Stride*y),left,0,w);
       Marshal.Copy(IntPtr.Add(dst.Scan0,dst.Stride*y),right,0,w);
       for(int x=0;x<w;x++){
        if(Different(left[x],right[x],tolerance)){
         Count++; minX=Math.Min(minX,x);maxX=Math.Max(maxX,x);
         minY=Math.Min(minY,y);maxY=Math.Max(maxY,y);
         line[x]=unchecked((int)0xFFFFB558);
        }else{
         int c=right[x],v=14+(((c>>16)&255)+2*((c>>8)&255)+(c&255))/14;
         line[x]=unchecked((int)0xFF000006)+v*0x10101;
        }
       }
       Marshal.Copy(line,0,IntPtr.Add(map.Scan0,map.Stride*y),w);
      }
     }finally{output.UnlockBits(map);b.UnlockBits(dst);a.UnlockBits(src);}
     if(Count>0){
      Area=Rectangle.FromLTRB(minX,minY,maxX+1,maxY+1);
      output.Save(mask,ImageFormat.Png);
     }
    }
   }
  }
 }
}
'@
}
$baseline=Get-ShareYReviewFolder $Reference
$now=Get-ShareYReviewFolder $Current
if($baseline -eq $now){throw 'Choose two different frame directories'}
if(!$Output){$Output=Join-Path $now ('compare-'+[guid]::NewGuid().ToString('N').Substring(0,8))}
$path=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$parent=Get-ShareYReviewFolder ([IO.Path]::GetDirectoryName($path))
if([IO.Path]::GetPathRoot($parent) -ne [IO.Path]::GetPathRoot($baseline) -or
   [IO.Path]::GetPathRoot($parent) -ne [IO.Path]::GetPathRoot($now)){throw 'Keep both inputs and report on the same local drive for relative links'}
if($path.StartsWith($baseline+'\',[StringComparison]::OrdinalIgnoreCase) -or (Test-Path -LiteralPath $path)){
 throw 'Use a new output directory outside the reference folder'
}
$groups=@(Get-ChildItem -LiteralPath $now -Directory -Filter 'frames-*' | Sort-Object Name)
if(!$groups.Count){throw 'No frame groups. Choose the folder containing Frames.md'}
$jobs=[Collections.Generic.List[object]]::new()
$pages=[ordered]@{label='Захват';record='Запись';gallery='Галерея';settings='Настройки';video='Видео и GIF';look='Внешний вид'}
foreach($group in $groups){
 if($group.Name -cnotmatch '^frames-(M1|M2|M3a)-(Narrowest|Widest)$'){throw "Unexpected group $($group.Name)"}
 $layout=$Matches[1]
 $display=$Matches[2]
 $target=Get-ShareYReviewFolder $group.FullName
 $source=Get-ShareYReviewFolder (Join-Path $baseline $group.Name)
 $dpi=Get-ShareYFrameDpi $target $layout $display
 if($dpi -ne (Get-ShareYFrameDpi $source $layout $display)){throw "DPI mismatch in $($group.Name)"}
 foreach($width in 1110,798,610){
  foreach($page in $pages.Keys){
   $name="$layout-$width-$page.png"
   $a=Join-Path $source $name
   $b=Join-Path $target $name
   $size=Test-ShareYFrameInput $a
   if($size -ne (Test-ShareYFrameInput $b)){throw "Size mismatch $name"}
   $jobs.Add([pscustomobject]@{Layout=$layout;Display=$display;Dpi=$dpi;Width=$width;Page=$page;Name=$name;A=$a;B=$b;Size=$size})
  }
 }
}
$report=(New-Item -ItemType Directory -Path $path).FullName
$baseUri=[uri]::new($report+'\')
function Get-ShareYFrameUrl([string]$File){
 return $baseUri.MakeRelativeUri([uri]::new($File)).OriginalString.Replace('(','%28').Replace(')','%29')
}
$rows=[Collections.Generic.List[object]]::new()
$links=[Collections.Generic.List[string]]::new()
$changed=0
foreach($job in $jobs){
 $mapName="$($job.Display)-$($job.Name)"
 $value=[ShareY.Review.PixelCountV1]::new($job.A,$job.B,(Join-Path $report $mapName),$Tolerance)
 $r=$value.Area
 $count=$value.Count
 $pct=(100*$count/($job.Size.Width*$job.Size.Height)).ToString('0.0000',[Globalization.CultureInfo]::InvariantCulture)
 $mask=''
 if($count -gt 0){
  $changed++
  $mask=$mapName
  $aLink=Get-ShareYFrameUrl $job.A
  $bLink=Get-ShareYFrameUrl $job.B
  $links.Add("| $($job.Layout) · $($job.Dpi) · $($job.Width) | $($pages[$job.Page]) | $count ($pct %) | $($r.X), $($r.Y) · $($r.Width) × $($r.Height) | [До]($aLink) · [После]($bLink) · [Карта]($mask) |")
 }
 $rows.Add([pscustomobject][ordered]@{Layout=$job.Layout;Display=$job.Display;DPI=$job.Dpi;LogicalWidth=$job.Width;Page=$job.Page;Width=$job.Size.Width;Height=$job.Size.Height;Tolerance=$Tolerance;Pixels=$count;Percent=$pct;X=$r.X;Y=$r.Y;W=$r.Width;H=$r.Height;Map=$mask})
}
$csvOptions=@{}
if($PSVersionTable.PSVersion.Major -lt 6){$csvOptions['NoTypeInformation']=$true}
$rows|Export-Csv -LiteralPath "$report\Pixels.csv" -Delimiter ';' -Encoding UTF8 @csvOptions
@(
 '# ShareY · Изменения в окне'
 ''
 "Проверено $($rows.Count) снимков. С изменениями $changed. Порог по каждому каналу RGBA равен $Tolerance из 255. [Все результаты](Pixels.csv)"
 ''
 if($changed){
  'Оранжевые точки на карте обозначают отличия. Область указана в физических пикселях от левого верхнего угла. Время, фокус, сглаживание и состояние загрузки также могут менять пиксели.'
  ''
  '| Вид · DPI · ширина | Страница | Пиксели | X, Y · размер | Снимки |'
  '|---|---|---|---|---|'
  $links
 }else{'Все проверенные изображения совпали с учётом порога.'}
) | Set-Content -LiteralPath "$report\Changes.md" -Encoding UTF8
Write-Output "Compared $($rows.Count) frames. Changed $changed. Tolerance $Tolerance."
Write-Output "Report $report\Changes.md"
if($FailOnChange -and $changed){throw "$changed frames differ"}
