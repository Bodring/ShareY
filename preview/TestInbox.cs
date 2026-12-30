#if PREVIEW_TEST
using System;
using System.Linq;
using System.Runtime.InteropServices;

namespace ShareYPreview {
 internal static partial class Program {
    private static bool AllowDormantProbe;
    internal static bool TrayProbePassed,ImageProbePassed,HoldProbePassed;
    internal static long ReservedStack,ProbeAllocated;
    [DllImport("kernel32.dll")]
    private static extern void GetCurrentThreadStackLimits(out UIntPtr lower,out UIntPtr upper);
    private static void ProbeStack(){
        GetCurrentThreadStackLimits(out var lower,out var upper);
        ReservedStack=(long)(upper.ToUInt64()-lower.ToUInt64());
    }
    // Before starting either STA, drive the actual notification bridge with
    // artificial metadata. No program or system clipboard is opened.
    private static void ProbeInbox(){
        if(!Quiet||shell!=null||queue.Count!=0||Ini!=null||TrayOnly)throw new InvalidOperationException();
        TrayOnly=AllowDormantProbe=true;
        IntPtr details=Marshal.StringToHGlobalUni("0,1280,720,0");
        IntPtr png=Marshal.AllocHGlobal(128*1024);
        try{
            for(int i=0;i<2000;i++){
                Receive(Event.Config,5,8,details);
                Receive(Event.Done,1,0,IntPtr.Zero);
                Receive(Event.File,0,i+1,details);
                Receive(Event.Copied,0,1,IntPtr.Zero);
                Receive(Event.Record,10,i,details);
            }
            TrayProbePassed=queue.Count==0&&Flags==9&&Conflicts==5&&dormantRecord==10&&dormantCopy==2000&&
                dormantTime==1999&&dormantDetails=="0,1280,720,0";
            Receive(Event.Record,-1,0,IntPtr.Zero);
            TrayProbePassed&=dormantRecord==-1&&dormantDetails==null&&
                !DeferTray(Event.Error,0,0,IntPtr.Zero)&&!DeferTray(Event.Show,0,0,IntPtr.Zero);
            var source=new byte[128*1024];source[0]=137;
            Marshal.Copy(source,0,png,source.Length);
            Receive(Event.MemoryClip,source.Length,2001,png);
            var old=pendingImage.ProbeBytes;
            Receive(Event.ClipExpired,0,2000,IntPtr.Zero);
            HoldProbePassed=queue.Count==0&&dormantPath==null&&old!=null&&old[0]==137;
            Receive(Event.ClipExpired,0,2001,IntPtr.Zero);
            HoldProbePassed&=!pendingImage.Waiting&&old.All(v=>v==0)&&queue.Count==0;
            Receive(Event.MemoryClip,source.Length,2002,png);
            old=pendingImage.ProbeBytes;
            Receive(Event.File,0,2003,details);
            HoldProbePassed&=dormantCopy==2003&&old.All(v=>v==0)&&!pendingImage.Waiting;
            Receive(Event.ClipExpired,0,2003,IntPtr.Zero);
            HoldProbePassed&=dormantPath==null&&dormantCopy==0&&queue.Count==0;
            AllowDormantProbe=false; // listener unavailable, require an immediate dispatch
            var before=GC.GetAllocatedBytesForCurrentThread();
            for(int seq=1;seq<=64;seq++){
                source[source.Length-1]=(byte)seq;
                Marshal.Copy(source,0,png,source.Length);
                Receive(Event.MemoryClip,source.Length,seq,png);
            }
            ProbeAllocated=GC.GetAllocatedBytesForCurrentThread()-before;
            var last=pendingImage.ProbeBytes;
            ImageProbePassed=queue.Count==1&&deliveryQueued&&last!=null&&last.SequenceEqual(source)&&ProbeAllocated<256*1024;
            Receive(Event.MemoryClip,source.Length-10,65,png);
            ImageProbePassed&=queue.Count==1&&last.All(v=>v==0);
            var next=pendingImage.Take(out uint version,out DateTime captured);
            ImageProbePassed&=version==65&&captured!=default&&next!=null&&next.Length==source.Length-10&&next[0]==137;
            Array.Clear(next,0,next.Length);
        }finally{
            Marshal.FreeHGlobal(details);Marshal.FreeHGlobal(png);
            queue.Clear();pendingImage.Clear();deliveryQueued=AllowDormantProbe=false;dormantPath=null;dormantCopy=0;
            TrayOnly=false;Conflicts=Flags=dormantTime=0;dormantRecord=-1;dormantDetails=null;
        }
    }
 }
}
#endif
