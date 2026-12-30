param([long]$Window,[int]$OwnerId,[string]$CopyRoot,[switch]$Viewer,[switch]$StressGroup,[string]$ExampleDigest,[switch]$Probe,[switch]$LookupOnly,[switch]$UseEnter,[switch]$CheckTree)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
$work=(Resolve-Path -LiteralPath "$PSScriptRoot\..\..\work\sharey-four").Path
$hostLeaf=if(!$Probe -and !(Test-Path -LiteralPath "$CopyRoot\ShareY.exe" -PathType Leaf)){'ShareY Preview.exe'}else{'ShareY.exe'}
$hostCaption=[IO.Path]::GetFileNameWithoutExtension($hostLeaf)
$hostPath=(Resolve-Path -LiteralPath (Join-Path $CopyRoot $hostLeaf)).Path
if($Probe){
 $probeRoot=(Get-Item -LiteralPath $CopyRoot)
 $fixture=$probeRoot.Parent
 if(!$fixture -or $fixture.Parent.FullName -ne $work -or $probeRoot.Name -ne 'run' -or
   (($fixture.Attributes -bor $probeRoot.Attributes) -band [IO.FileAttributes]::ReparsePoint) -or
   $CopyRoot -ne $probeRoot.FullName -or $hostPath -ne "$CopyRoot\ShareY.exe" -or
   (Get-Content -LiteralPath "$fixture\preview4.variant" -Raw).Trim() -ne 'test' -or
   (Get-Content -LiteralPath "$fixture\flavor.txt" -Raw).Trim() -ne 'test' -or
   (Get-Content -LiteralPath "$fixture\qa\access-$OwnerId.hwnd" -Raw) -ne "$Window"){throw 'Wrong test path'}
}
if((!$Probe -and !$hostPath.StartsWith($work+'\bench-',[StringComparison]::OrdinalIgnoreCase)) -or (Get-Process -Id $OwnerId).Path -ne $hostPath){throw 'Not an isolated benchmark'}
$root=[System.Windows.Automation.AutomationElement]::FromHandle([IntPtr]$Window)
if($root.Current.ProcessId -ne $OwnerId -or $root.Current.Name -ne $hostCaption){throw 'Wrong test window'}
if($Probe -or $hostLeaf -eq 'ShareY.exe' -or $CopyRoot.EndsWith('1.0.0-4')){
 Add-Type -AssemblyName Accessibility
 Add-Type -CompilerOptions '/nowarn:1701' -ReferencedAssemblies ([Accessibility.IAccessible].Assembly.Location) -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using Accessibility;
public static class M1Actions {
    [DllImport("oleacc.dll")] private static extern int AccessibleObjectFromWindow(IntPtr hwnd,uint id,ref Guid iid,[MarshalAs(UnmanagedType.Interface)]out IAccessible result);
    [DllImport("user32.dll")] private static extern IntPtr GetWindow(IntPtr window,int cmd);
    [DllImport("user32.dll")] private static extern int GetWindowThreadProcessId(IntPtr h,out int owner);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int GetWindowText(IntPtr h,System.Text.StringBuilder text,int n);
    [DllImport("user32.dll")] private static extern bool PostMessage(IntPtr h,uint msg,IntPtr w,IntPtr l);
    [DllImport("oleacc.dll")] private static extern int WindowFromAccessibleObject(IAccessible obj,out IntPtr window);
    [DllImport("oleacc.dll")] private static extern int AccessibleChildren(IAccessible root,int first,int count,
        [Out,MarshalAs(UnmanagedType.LPArray,SizeParamIndex=2)]object[] children,out int read);
    public static string Tree(IntPtr hwnd,string filename,int expected){
        Guid iid=typeof(IAccessible).GUID;
        IAccessible root;
        Marshal.ThrowExceptionForHR(AccessibleObjectFromWindow(hwnd,0xfffffffc,ref iid,out root));
        int count=root.accChildCount,read=0,files=0,inputs=0,checkedFile=0;
        if(count<10||count>1024)throw new InvalidOperationException("Empty surface");
        var all=new object[count];
        Marshal.ThrowExceptionForHR(AccessibleChildren(root,0,count,all,out read));
        if(read!=count)throw new InvalidOperationException("Incomplete enumeration "+read+"/"+count);
        for(int i=0;i<count;i++){
            var item=all[i] as IAccessible;
            if(item==null)throw new InvalidOperationException("Missing provider for "+(i+1)+" "+all[i]);
            string name=item.get_accName(0);
            if(string.IsNullOrWhiteSpace(name))throw new InvalidOperationException("Empty name for "+(i+1));
            int role=Convert.ToInt32(item.get_accRole(0));
            if(role==42)inputs++;
            if(role!=34)continue;
            files++;
            if(name!=filename)continue;
            IntPtr owner;
            Marshal.ThrowExceptionForHR(WindowFromAccessibleObject(item,out owner));
            if(owner!=hwnd)throw new InvalidOperationException("Wrong owner");
            int x,y,w,h;
            item.accLocation(out x,out y,out w,out h,0);
            if(w<=0||h<=0)throw new InvalidOperationException("No location");
            var target=root.accHitTest(x+w/2,y+h/2) as IAccessible;
            if(target==null||target.get_accName(0)!=name)throw new InvalidOperationException("Hit mismatch");
            var parent=item.accParent as IAccessible;
            if(parent==null||parent.accChildCount!=count)throw new InvalidOperationException("Wrong parent");
            if(string.IsNullOrEmpty(item.get_accDefaultAction(0)))throw new InvalidOperationException("No action");
            if((Convert.ToInt32(item.get_accState(0))&0x100000)==0)throw new InvalidOperationException("Not focusable");
            checkedFile++;
        }
        var result=("MSAA "+count+" controls, "+files+" files, "+inputs+" text inputs, "+checkedFile+" fixture");
        if(checkedFile!=1||inputs!=expected)throw new InvalidOperationException(result);
        return result;
    }
    public static bool CloseFixture(IntPtr parent,int pid,bool close){
        IntPtr dialog=GetWindow(parent,6);
        if(dialog==IntPtr.Zero||dialog==parent)return false;
        int owner;
        var name=new System.Text.StringBuilder(100);
        if(GetWindowThreadProcessId(dialog,out owner)==0||owner!=pid||GetWindowText(dialog,name,100)==0||
           name.ToString()!="Рассвет.jpg")throw new InvalidOperationException("Unexpected viewer");
        if(close&&!PostMessage(dialog,16,IntPtr.Zero,IntPtr.Zero))throw new InvalidOperationException("Viewer remains open");
        return true;
    }
    public static void OpenSelected(IntPtr hwnd,int pid){
        PressKey(hwnd,pid,13);
    }
    public static void CloseSearch(IntPtr hwnd,int pid){
        PressKey(hwnd,pid,27);
    }
    private static void PressKey(IntPtr hwnd,int pid,int key){
        int owner;
        if(GetWindowThreadProcessId(hwnd,out owner)==0||owner!=pid||
           !PostMessage(hwnd,0x100,(IntPtr)key,(IntPtr)1)||!PostMessage(hwnd,0x101,(IntPtr)key,(IntPtr)unchecked((int)0xc0000001)))
            throw new InvalidOperationException("Cannot send fixture key");
    }
    public static bool Find(IntPtr hwnd,string name,bool click){
        Guid id=typeof(IAccessible).GUID;
        IAccessible ui;
        Marshal.ThrowExceptionForHR(AccessibleObjectFromWindow(hwnd,0xfffffffc,ref id,out ui));
        int count=ui.accChildCount;
        for(int i=1;i<=count;i++) {
            IAccessible item;
            try { item=ui.get_accChild(i) as IAccessible; }
            catch(Exception e){throw new InvalidOperationException("Child "+i+" "+e,e);}
            if(item==null) continue;
            string title=(item.get_accName(0)??"").Trim();
            if(name==title || (!click && title.StartsWith(name+" ",StringComparison.Ordinal))) {
                if(click)item.accDoDefaultAction(0);
                return true;
            }
        }
        return false;
    }
}
"@
 if($CheckTree){
   if(!$Probe){throw 'Test-only'}
   [M1Actions]::Tree([IntPtr]$Window,'Рассвет.jpg',0)
   if(![M1Actions]::Find([IntPtr]$Window,'Поиск в галерее',$true)){throw 'Missing search button'}
   Start-Sleep -Milliseconds 500
   [M1Actions]::Tree([IntPtr]$Window,'Рассвет.jpg',1)
   & "$fixture/ProbeAccess.exe" "$Window" "$OwnerId"
   $native=$LASTEXITCODE
   # Supplemental legacy .NET proxy diagnostics. Native UIA and MSAA are checked independently.
   $all=$root.FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)
   $pictures=@($all|Where-Object {$_.Current.Name -eq 'Рассвет.jpg'})
   $edits=@($all|Where-Object {$_.Current.ControlType -eq [System.Windows.Automation.ControlType]::Edit})
   Write-Output "PowerShell .NET proxy $($all.Count) descendants, $($pictures.Count) fixture, $($edits.Count) edit"
   if(!$pictures.Count -or !$edits.Count){
     Write-Output "UIA root $($root.Current.ControlType.ProgrammaticName) $($root.Current.ClassName)"
     $all | Select-Object -First 6 | ForEach-Object {Write-Output "$($_.Current.ControlType.ProgrammaticName) $($_.Current.ClassName) $($_.Current.Name)"}
     if($native){throw 'Missing UIA picture or input'}
   }
   if($native){throw 'Native UI Automation failed'}
   # Each group starts with the search edit closed on the same test window.
   [M1Actions]::CloseSearch([IntPtr]$Window,$OwnerId)
   Start-Sleep -Milliseconds 250
   [M1Actions]::Tree([IntPtr]$Window,'Рассвет.jpg',0)
   exit 0
 }
 if($ExampleDigest){
   $bin=Join-Path $CopyRoot 'Modules\text-stats\tool.exe'
   if((Get-FileHash -LiteralPath $bin -Algorithm SHA256).Hash -ne $ExampleDigest){throw 'Example mismatch'}
   if(![M1Actions]::Find([IntPtr]$Window,'Статистика текста',$true)){throw 'Missing text tool'}
   exit 0
 }
 if($Viewer){
   $rounds=if($StressGroup){25}else{10}
   for($i=1;$i -le $rounds;$i++){
     if($LookupOnly){
       if(![M1Actions]::Find([IntPtr]$Window,'Рассвет.jpg',$false)){throw 'Missing fixture'}
       continue
     }
     if($UseEnter -and $i -gt 1){[M1Actions]::OpenSelected([IntPtr]$Window,$OwnerId)}
     elseif(![M1Actions]::Find([IntPtr]$Window,'Рассвет.jpg',$true)){throw 'Missing fixture'}
     if($StressGroup){Start-Sleep -Milliseconds 235}else{Start-Sleep -Milliseconds 550}
     if(![M1Actions]::CloseFixture([IntPtr]$Window,$OwnerId,$true)){throw 'Viewer did not open'}
     if($StressGroup){Start-Sleep -Milliseconds 135}else{Start-Sleep -Milliseconds 300}
     if([M1Actions]::CloseFixture([IntPtr]$Window,$OwnerId,$false)){throw 'Failed to return to gallery'}
     Write-Output "Closed viewer $i"
   }
   exit 0
 }
 if(![M1Actions]::Find([IntPtr]$Window,'Внешний вид',$true)){throw 'Missing appearance command'}
 Start-Sleep -Milliseconds 400
 if(![M1Actions]::Find([IntPtr]$Window,'Предпросмотр',$false) -or ![M1Actions]::Find([IntPtr]$Window,'Боковая панель',$false)){throw 'Missing appearance controls'}
 Write-Output 'Appearance page, MSAA confirmed'
 exit 0
}
function Get-ShareYEntries {
 $root.FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)
}
if($Viewer){
 function Get-ShareYButton([string]$Title) {
   $test=[System.Windows.Automation.PropertyCondition]::new([System.Windows.Automation.AutomationElement]::NameProperty,$Title)
   $buttonTest=[System.Windows.Automation.PropertyCondition]::new([System.Windows.Automation.AutomationElement]::ControlTypeProperty,[System.Windows.Automation.ControlType]::Button)
   $match=[System.Windows.Automation.AndCondition]::new($test,$buttonTest)
   $item=$root.FindFirst([System.Windows.Automation.TreeScope]::Descendants,$match)
   if($item -and $item.Current.IsEnabled){return $item}
 }
 function Invoke-ShareYFixtureButton($Button) {
   if(!$Button -or (Get-Process -Id $OwnerId).Path -ne $hostPath){throw 'Unavailable fixture control'}
   $pattern=$null
   if($Button.TryGetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern,[ref]$pattern)){
       $pattern.Invoke()
   }elseif($Button.Current.Name -match '^Рассвет(\.jpg)?(,|$)' -and $Button.TryGetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern,[ref]$pattern)){
       $pattern.Toggle()
   }else{
       throw ('Unsupported fixture action '+$Button.Current.Name+' '+($Button.GetSupportedPatterns().ProgrammaticName -join ','))
   }
 }
 $pick=$null
 for($try=0;$try -lt 6 -and !$pick;$try++){
    Start-Sleep -Milliseconds 400
    foreach($item in (Get-ShareYEntries)){
      if($item.Current.Name -match '^Рассвет(\.jpg)?(,|$)' -and $item.Current.ControlType -eq [System.Windows.Automation.ControlType]::Button){
          $pick=$item.Current.Name;break
      }
    }
 }
 if(!$pick){
    foreach($item in (Get-ShareYEntries)){
       if($item.Current.Name -match 'Рассвет|Пример [0-9]|Изображения|Галерея|имя файла|Шкала дат|Проверка\.(mp4|gif)'){
           Write-Output ($item.Current.ControlType.ProgrammaticName+' '+$item.Current.Name+' '+($item.GetSupportedPatterns().ProgrammaticName -join ','))
       }
    }
    throw 'Synthetic image not present'
 }
 for($i=1;$i -le 10;$i++){
   $open=Get-ShareYButton 'Открыть'
   if(!$open){
     Invoke-ShareYFixtureButton (Get-ShareYButton $pick)
     Start-Sleep -Milliseconds 300
     $open=Get-ShareYButton 'Открыть'
   }
   Invoke-ShareYFixtureButton $open
   Start-Sleep -Milliseconds 550
   $close=Get-ShareYButton 'Закрыть просмотр · Esc'
   if(!$close){throw 'Viewer not present'}
   Invoke-ShareYFixtureButton $close
   Start-Sleep -Milliseconds 300
   if(!(Get-ShareYButton $pick)){throw 'Failed to return to gallery'}
   Write-Output "Closed viewer $i"
 }
 exit 0
}
$look=$null
for($i=0;$i -lt 15 -and !$look;$i++){
 foreach($item in (Get-ShareYEntries)){
   if($item.Current.Name.Trim() -match '^Внешний вид(\s|$)' -and $item.Current.IsEnabled -and
      $item.Current.ControlType -eq [System.Windows.Automation.ControlType]::Button){
      $look=$item;break
   }
 }
 if(!$look){Start-Sleep -Milliseconds 300}
}
if(!$look){throw 'Settings not accessible'}
if((Get-Process -Id $OwnerId).Path -ne $hostPath){throw 'Owner changed'}
$invoke=$look.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern)
$invoke.Invoke()
for($i=0;$i -lt 15;$i++){
 Start-Sleep -Milliseconds 250
 $seen=0
 foreach($item in (Get-ShareYEntries)){
    if($item.Current.Name.Trim() -match '^(Предпросмотр|Боковая панель|Шрифт|Значки)(\s|$)'){$seen++}
    if($seen -ge 2){Write-Output 'Appearance page, UI Automation confirmed';exit 0}
 }
}
throw 'Appearance page not confirmed'
