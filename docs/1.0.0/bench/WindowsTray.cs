using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

// A passive observer for the two release binaries, restricted to disposable CI desktops.
public static class WindowsTray
{
    [StructLayout(LayoutKind.Sequential)]
    struct Memory
    {
        public uint cb, pageFaults;
        public ulong peakWS, ws, peakPaged, paged, peakNonPaged, nonPaged, pagefile, peakPagefile;
        public ulong commit, privateWS, sharedCommit;
    }

    [StructLayout(LayoutKind.Sequential)]
    struct Icon
    {
        public uint size;
        public IntPtr hwnd;
        public uint id;
        public Guid guid;
    }

    [StructLayout(LayoutKind.Sequential)]
    struct Rect { public int left, top, right, bottom; }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct Entry
    {
        public uint size, usage, id;
        public UIntPtr heap;
        public uint module, threads, parent;
        public int priority;
        public uint flags;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string name;
    }

    delegate bool Visit(IntPtr h, IntPtr data);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool K32GetProcessMemoryInfo(IntPtr process, out Memory memory, int size);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr CreateToolhelp32Snapshot(uint mask, uint pid);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool Process32FirstW(IntPtr h, ref Entry entry);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool Process32NextW(IntPtr h, ref Entry entry);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowW(string cls, string caption);
    [DllImport("user32.dll")] static extern bool EnumWindows(Visit callback, IntPtr arg);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out Rect r);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, StringBuilder title, int length);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, UIntPtr wp, IntPtr lp, uint flags, uint ms, out UIntPtr result);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint msg, IntPtr wp, IntPtr lp);
    [DllImport("shell32.dll")] static extern int Shell_NotifyIconGetRect(ref Icon icon, out Rect rect);
    [DllImport("winmm.dll")] static extern uint timeBeginPeriod(uint ms);
    [DllImport("winmm.dll")] static extern uint timeEndPeriod(uint ms);

    public sealed class Row
    {
        public string App { get; set; }
        public int Pair { get; set; }
        public int Order { get; set; }
        public int Second { get; set; }
        public double HostMs { get; set; }
        public double TrayMs { get; set; }
        public int IconResult { get; set; }
        public int Processes { get; set; }
        public ulong PrivateWSBytes { get; set; }
        public ulong WSBytes { get; set; }
        public ulong CommitBytes { get; set; }
        public double CpuMs { get; set; }
        public double OpenMs { get; set; }
        public ulong WindowPrivateWSBytes { get; set; }
        public int WindowProcesses { get; set; }
    }

    static HashSet<uint> Tree(uint pid)
    {
        var snap = CreateToolhelp32Snapshot(2, 0);
        if (snap == new IntPtr(-1)) throw new Win32Exception();
        var children = new List<(uint child, uint parent)>();
        try {
            var entry = new Entry { size = (uint)Marshal.SizeOf<Entry>() };
            if (!Process32FirstW(snap, ref entry)) throw new Win32Exception();
            do { children.Add((entry.id, entry.parent)); }
            while (Process32NextW(snap, ref entry));
            if (Marshal.GetLastWin32Error() != 18) throw new Win32Exception();
        } finally { CloseHandle(snap); }
        var tree = new HashSet<uint> { pid };
        int count;
        do {
            count = tree.Count;
            foreach (var item in children) if (tree.Contains(item.parent)) tree.Add(item.child);
        } while (count != tree.Count);
        return tree;
    }

    static Row Sample(Process root)
    {
        var row = new Row();
        foreach (var pid in Tree((uint)root.Id)) {
            using var p = Process.GetProcessById((int)pid);
            if (!K32GetProcessMemoryInfo(p.Handle, out var mem, Marshal.SizeOf<Memory>())) throw new Win32Exception();
            row.Processes++;
            row.PrivateWSBytes += mem.privateWS;
            row.WSBytes += mem.ws;
            row.CommitBytes += mem.commit;
            row.CpuMs += p.TotalProcessorTime.TotalMilliseconds;
        }
        if (row.PrivateWSBytes == 0 || root.HasExited) throw new InvalidOperationException("Missing live working set");
        return row;
    }

    static bool Owned(IntPtr h, int pid) =>
        h != IntPtr.Zero && GetWindowThreadProcessId(h, out uint owner) != 0 && owner == pid;

    static bool Responds(IntPtr h) =>
        SendMessageTimeoutW(h, 0, UIntPtr.Zero, IntPtr.Zero, 3, 100, out _) != IntPtr.Zero;

    static IntPtr MainWindow(int pid, string app)
    {
        IntPtr result = IntPtr.Zero;
        EnumWindows((h, unused) => {
            if (!Owned(h, pid) || !IsWindowVisible(h) || !GetWindowRect(h, out var r) ||
                r.right - r.left < 500 || r.bottom - r.top < 250) return true;
            var title = new StringBuilder(256);
            GetWindowTextW(h, title, title.Capacity);
            if (!title.ToString().StartsWith(app, StringComparison.OrdinalIgnoreCase)) return true;
            result = h;
            return false;
        }, IntPtr.Zero);
        return result;
    }

    static Process NewProcess(string exe, string args)
    {
        return new Process { StartInfo = new ProcessStartInfo(exe, args) {
            WorkingDirectory = Path.GetDirectoryName(exe), UseShellExecute = false,
            WindowStyle = ProcessWindowStyle.Hidden
        }};
    }

    static double Ms(Stopwatch watch) => Math.Round(watch.Elapsed.TotalMilliseconds, 3);

    public static Row[] Run(string exe, bool isY, int pair, int order)
    {
        if (Environment.GetEnvironmentVariable("GITHUB_ACTIONS") != "true" ||
            Environment.GetEnvironmentVariable("RUNNER_ENVIRONMENT") != "github-hosted" ||
            !Environment.Is64BitProcess) throw new InvalidOperationException("Requires isolated Windows x64 CI");
        var app = isY ? "ShareY" : "ShareX";
        if (Path.GetFileName(exe) != app + ".exe" || Process.GetProcessesByName(app).Length != 0)
            throw new InvalidOperationException("Unexpected instance");
        using var proc = NewProcess(exe, isY ? "--tray" : "-silent -nohotkeys");
        var watch = new Stopwatch();
        var rows = new List<Row>(3);
        var icon = new Icon { size = (uint)Marshal.SizeOf<Icon>(), id = 1 };
        bool started = false;
        int hr = -1;
        double hostMs = -1, trayMs = -1;
        if (timeBeginPeriod(1) != 0) throw new InvalidOperationException("Timer request failed");
        try {
            watch.Start();
            started = proc.Start();
            if (!started) throw new InvalidOperationException("Start failed");
            var pid = proc.Id;
            while (watch.ElapsedMilliseconds < 7000) {
                if (proc.HasExited) throw new InvalidOperationException(app + " exited during launch");
                IntPtr h = FindWindowW(isY ? "ShareY_Preview_4_Tray" : null, isY ? "ShareY" : "ShareX - Hotkey host");
                if (Owned(h, pid)) {
                    icon.hwnd = h;
                    if (hostMs < 0 && Responds(h)) hostMs = Ms(watch);
                    hr = Shell_NotifyIconGetRect(ref icon, out var r);
                    if (hr == 0 && r.right > r.left && r.bottom > r.top && Responds(h)) {
                        trayMs = Ms(watch);
                        if (hostMs < 0) hostMs = trayMs;
                        break;
                    }
                }
                Thread.Sleep(hostMs < 0 || watch.ElapsedMilliseconds < 3000 ? 1 : 50);
            }
            if (hostMs < 0) throw new InvalidOperationException(app + " tray owner unavailable");
            for (int t = 8; t <= 10; ++t) {
                int delay = t * 1000 - (int)watch.ElapsedMilliseconds;
                if (delay > 0) Thread.Sleep(delay);
                if (Math.Abs(watch.ElapsedMilliseconds - t * 1000) > 250 ||
                    !Owned(icon.hwnd, pid) || MainWindow(pid, app) != IntPtr.Zero) {
                    throw new InvalidOperationException(app + " is not idle in the tray");
                }
                var row = Sample(proc);
                row.App = app;
                row.Pair = pair;
                row.Order = order;
                row.Second = t;
                row.HostMs = hostMs;
                row.TrayMs = trayMs;
                row.IconResult = hr;
                rows.Add(row);
            }

            // Both programs receive a normal second launch through their public CLI.
            using var activate = NewProcess(exe, isY ? "--capture" : "-OpenMainWindow");
            watch.Restart();
            if (!activate.Start()) throw new InvalidOperationException("Activation failed");
            double openMs = -1;
            while (!proc.HasExited && watch.ElapsedMilliseconds < 12000) {
                IntPtr window = MainWindow(pid, app);
                if (window != IntPtr.Zero && Responds(window)) {
                    openMs = Ms(watch);
                    break;
                }
                Thread.Sleep(1);
            }
            if (!activate.WaitForExit(8000) || activate.ExitCode != 0 || openMs < 0)
                throw new InvalidOperationException(app + " main window did not activate");
            Thread.Sleep(3000);
            if (MainWindow(pid, app) == IntPtr.Zero) throw new InvalidOperationException("Main window disappeared");
            var visible = Sample(proc);
            foreach (var row in rows) {
                row.OpenMs = openMs;
                row.WindowPrivateWSBytes = visible.PrivateWSBytes;
                row.WindowProcesses = visible.Processes;
            }
            if (isY) {
                if (!Owned(icon.hwnd, pid) || !PostMessageW(icon.hwnd, 16, IntPtr.Zero, IntPtr.Zero))
                    throw new InvalidOperationException("Missing tray");
            } else {
                using var exit = NewProcess(exe, "-ExitShareX");
                if (!exit.Start() || !exit.WaitForExit(10000) || exit.ExitCode != 0)
                    throw new InvalidOperationException("ShareX exit request failed");
            }
            if (!proc.WaitForExit(12000) || proc.ExitCode != 0)
                throw new InvalidOperationException(app + " did not shut down cleanly");
            return rows.ToArray();
        } finally {
            timeEndPeriod(1);
            // Only our own process object, after a failed trial on a disposable runner.
            if (started && !proc.HasExited) {
                proc.Kill();
                proc.WaitForExit(5000);
            }
        }
    }
}
