#requires -Version 7.2
<#
Run on 64-bit Windows 11 with both applications idle. The script launches its
own processes one at a time, without requesting a capture or a file upload.
Point -ShareY at an extracted portable build. Close both apps first.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ShareY,
    [string]$BaselineShareY,
    [string]$ShareX = "$env:ProgramFiles\ShareX\ShareX.exe",
    [ValidateRange(1,30)][int]$Pairs = 8,
    [string]$Output = (Join-Path $PWD 'measurements.csv')
)
$ErrorActionPreference = 'Stop'
if (![Environment]::Is64BitProcess -or !$IsWindows) { throw 'Use 64-bit PowerShell on Windows.' }
if (Test-Path -LiteralPath $Output) { throw 'Choose a new output file.' }
$Y = (Get-Item -LiteralPath $ShareY).FullName
$other = if ($BaselineShareY) { 'Baseline' } else { 'ShareX' }
$X = (Get-Item -LiteralPath $(if ($BaselineShareY) { $BaselineShareY } else { $ShareX })).FullName
$expected = if ($BaselineShareY) { 'ShareY.exe' } else { 'ShareX.exe' }
if ((Split-Path $Y -Leaf) -ne 'ShareY.exe' -or (Split-Path $X -Leaf) -ne $expected -or $Y -eq $X) { throw 'Check executable names.' }
if (Get-Process -Name ShareX,LiteCapture -ErrorAction SilentlyContinue) { throw 'Close ShareX or finish the active capture first.' }
if (Get-Process -Name ShareY -ErrorAction SilentlyContinue) { throw 'Close ShareY first.' }
if (!('TrayBenchmark' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
public static class TrayBenchmark {
    [StructLayout(LayoutKind.Sequential)]
    public struct MemoryCounters {
        public uint size, faults;
        public ulong peakWS, ws, peakPaged, paged, peakNonPaged, nonPaged;
        public ulong pagefile, peakPagefile, commit, privateWS, sharedCommit;
    }
    [DllImport("kernel32.dll", SetLastError=true)]
    static extern bool K32GetProcessMemoryInfo(IntPtr handle, out MemoryCounters c, int size);
    public static MemoryCounters Read(Process p) {
        MemoryCounters c;
        if(!K32GetProcessMemoryInfo(p.Handle,out c,Marshal.SizeOf<MemoryCounters>()) || c.privateWS==0)
            throw new InvalidOperationException("Cannot read private working set");
        return c;
    }
    public static double Launch(Process p) {
        var sw=Stopwatch.StartNew();
        if(!p.Start() || !p.WaitForInputIdle(15000) || p.HasExited)
            throw new InvalidOperationException("Startup failed or timed out");
        return sw.Elapsed.TotalMilliseconds;
    }
    delegate bool EnumProc(IntPtr window, IntPtr arg);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc proc, IntPtr arg);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd,out int pid);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr hwnd,StringBuilder s,int length);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr w, IntPtr l);
    public static void CloseTray(Process p) {
        EnumWindows((h,arg)=>{
            int id;GetWindowThreadProcessId(h,out id);
            if(id!=p.Id)return true;
            var cls=new StringBuilder(128);GetClassName(h,cls,128);
            if(cls.ToString()!="SXL_Tray_7_Native")return true;
            PostMessage(h,0x0010,IntPtr.Zero,IntPtr.Zero); // WM_CLOSE for our own tray instance
            return false;
        },IntPtr.Zero);
    }
}
'@
}

function Measure-TrayLaunch([string]$App, [int]$Pair, [int]$Order) {
    $isY = $App -ne 'ShareX'
    $file = if ($App -eq 'ShareY') { $Y } else { $X }
    $p = [Diagnostics.Process]::new()
    $p.StartInfo.FileName = $file
    $p.StartInfo.WorkingDirectory = Split-Path -LiteralPath $file
    $p.StartInfo.UseShellExecute = $false
    $p.StartInfo.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
    $p.StartInfo.Arguments = if ($isY) { '--tray' } else { '-silent -multi -sandbox -nohotkeys' }
    $version = (Get-Item -LiteralPath $file).VersionInfo.ProductVersion
    try {
        $elapsed = [TrayBenchmark]::Launch($p)
        $watch = [Diagnostics.Stopwatch]::StartNew()
        foreach ($second in 8,9,10) {
            $left = $second*1000 - $watch.ElapsedMilliseconds
            if ($left -gt 0) { Start-Sleep -Milliseconds $left }
            $p.Refresh()
            if ($p.HasExited -or (Get-Process -Name LiteCapture -ErrorAction SilentlyContinue)) {
                throw 'Unexpected exit or active capture. Discard this run.'
            }
            $mem = [TrayBenchmark]::Read($p)
            [pscustomobject]@{
                Pair = $Pair
                Order = $Order
                App = $App
                Version = $version
                InputIdleMs = $elapsed.ToString("F3",[cultureinfo]::InvariantCulture)
                SampleSecond = $second
                PrivateWSBytes = $mem.privateWS
                WorkingSetBytes = $mem.ws
                CommitBytes = $mem.commit
                CpuMs = $p.TotalProcessorTime.TotalMilliseconds.ToString("F3",[cultureinfo]::InvariantCulture)
            }
        }
    } finally {
        try {
            if (!$p.HasExited) {
                if ($isY) { [TrayBenchmark]::CloseTray($p); $null = $p.WaitForExit(3000) }
                if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
            }
        } finally { $p.Dispose() }
    }
}

# Pair 0 warms both executables and the measurement code. Keep it in the CSV.
for ($pair=0; $pair -le $Pairs; $pair++) {
    $apps = if ($pair % 2) { 'ShareY',$other } else { $other,'ShareY' }
    for ($i=0; $i -lt 2; $i++) {
        $rows = @(Measure-TrayLaunch -App $apps[$i] -Pair $pair -Order ($i+1))
        $rows | Export-Csv -Encoding utf8 -LiteralPath $Output -Append
        '{0} {1} idle={2} ms, private={3:n2} MiB, WS={4:n2} MiB' -f $pair,$apps[$i],$rows[0].InputIdleMs,($rows[1].PrivateWSBytes/1MB),($rows[1].WorkingSetBytes/1MB)
        Start-Sleep -Milliseconds 400
    }
}
