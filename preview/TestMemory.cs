#if PREVIEW_TEST
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private static byte[] SampleArt(bool codes=false){
        using(var im=new Bitmap(codes?910:960,codes?510:360))
        using(var g=Graphics.FromImage(im))
        using(var ms=new MemoryStream()){
            g.Clear(Color.White);
            if(codes){
                var rows=File.ReadAllLines(Path.Combine(Program.Home,"src","tests","QRPatterns.h"));
                for(int i=0;i<2;i++){
                    int at=Array.FindIndex(rows,s=>s.Contains("qrTest"+i+"["));
                    for(int k=at+1;rows[k].Contains("\"");k++){
                        string row=rows[k].Split('"')[1];
                        for(int x=0;x<row.Length;x++)if(row[x]=='#')g.FillRectangle(Brushes.Black,35+i*450+x*10,61+(k-at-1)*10,10,10);
                    }
                }
            }else{
                using(var font=new Font("Segoe UI",36)){
                    g.DrawString("Example document",font,Brushes.DimGray,55,22);
                    g.DrawString("Password: Example42",font,Brushes.Black,55,116);
                    g.DrawString("Token = Sample",font,Brushes.Black,55,200);
                }
            }
            im.Save(ms,ImageFormat.Png);return ms.ToArray();
        }
    }
    private void CheckClipLifetime(byte[] fixture,Action<bool,string> check){
        var first=(byte[])fixture.Clone();
        var late=(byte[])fixture.Clone();
        var next=(byte[])fixture.Clone();
        uint old=++fakeSequence;
        FromMemory(first,old);
        var original=memoryImage;
        using(var reader=original.Borrow()){
            using(var second=original.Borrow()){
                FromMemory(next,++fakeSequence);
                FromMemory(late,old);
                check(original.Expired.IsCancellationRequested&&original.Png==null&&reader.Bytes==first&&
                    second.Bytes.SequenceEqual(fixture),"retired clip remains readable until pending work finishes");
                check(memoryImage.Png==next&&late.All(b=>b==0),"late payload wiped without dropping the newer clip");
            }
            check(reader.Bytes.SequenceEqual(fixture),"a second reader cannot clear an active save");
        }
        check(first.All(b=>b==0),"old PNG wiped after the final reader");
        ForgetClipboard();
        check(next.All(b=>b==0),"unreferenced PNG wiped on invalidation");
        var response=new byte[65539];
        for(int i=0;i<response.Length;i++)response[i]=(byte)i;
        using(var input=new MemoryStream(response)){
            var output=ReadWorkerReply(input,response.Length,CancellationToken.None);
            check(output.SequenceEqual(response),"pipe reply preserved to exact byte limit");
            input.Position=0;
            bool rejected=false;
            try{ReadWorkerReply(input,response.Length-1,CancellationToken.None);}catch(InvalidDataException){rejected=true;}
            check(rejected,"oversized worker reply rejected");
        }
        using(var cancel=new CancellationTokenSource()){
            var waiting=new PendingReply<byte>(response,cancel.Token);
            var text=new[]{"Example"};
            var codes=new PendingReply<string>(text,cancel.Token);
            cancel.Cancel();
            check(response.All(b=>b==0)&&text[0]==null,"cancel pending OCR and QR replies before UI delivery");
        }
        using(var cancel=new CancellationTokenSource()){
            var reply=new PendingReply<byte>(new byte[]{1,2},cancel.Token);
            var claimed=reply.Take();cancel.Cancel();
            check(claimed[0]==1&&claimed[1]==2,"copy owns the result after handoff");
        }
    }
    private async Task CheckCodeWindow(Action<bool,string> check,Action<string> say,Func<Func<bool>,Task> until){
        // Simulate a BOM-enabled parent without changing the OS console code page.
        Console.InputEncoding=new UnicodeEncoding(false,true,true);
        check(Console.InputEncoding.GetPreamble().Length>0,"binary pipe preamble precondition");
        var pattern=SampleArt(true);lastCopyTest=null;
        FromMemory((byte[])pattern.Clone(),++fakeSequence);Refresh();
        var shot=memoryImage;
        using(var d=new CodeDialog(this,shot)){
            d.Show(this);await until(()=>d.Complete);
            say("QR "+d.Summary+" count="+d.Count);
            check(d.Count==2&&lastCopyTest==null,"S32-03 two real codes, no automatic navigation or copying");
            check(Console.InputEncoding.GetPreamble().Length==0,"binary input header preserved even with a BOM-enabled parent");
            if(d.HasLink)d.Change(1);
            check(!d.HasLink&&d.Displayed.Contains("Привет")&&d.Displayed.Contains("\r\n"),"multiline Unicode, no link for arbitrary text");
            d.Use(true);check(lastCopyTest==null,"non URL cannot be opened");
            d.Use(false);check(lastCopyTest=="Привет, ShareY!\nLine 2 🙂","explicit copy preserves the original LF and Unicode");
            lastCopyTest=null;d.Change(1);d.Refresh();
            check(d.HasLink&&d.Displayed.Contains("example.org")&&lastCopyTest==null,"link visible but dormant until a separate command");
            using(var bmp=new Bitmap(d.ClientSize.Width,d.ClientSize.Height))
            using(var g=Graphics.FromImage(bmp)){
                IntPtr dc=g.GetHdc();bool ok;
                try{ok=PrintWindow(d.Handle,dc,1);}finally{g.ReleaseHdc(dc);}
                check(ok,"PrintWindow codes of fixture only");
                bmp.Save(Path.Combine(Program.Home,"..","qa","code-preview.png"),ImageFormat.Png);
            }
            d.Use(true);check(lastCopyTest!=null&&lastCopyTest.Contains("example.org"),"intercepted browser action without network");
            d.Close();check(d.Count==0,"QR payload dropped on close");
        }
        lastCopyTest=null;
        using(var pending=new CodeDialog(this,shot)){
            pending.Show(this);fakeSequence++;CheckClipboard();await until(()=>pending.Complete);
            check(pending.Count==0&&lastCopyTest==null,"late code ignored after source invalidation");pending.Close();
        }
        FromMemory(pattern,++fakeSequence);
        using(var quick=new CodeDialog(this,memoryImage)){
            quick.Show(this);quick.Close();await until(()=>quick.Complete);
            check(quick.Count==0,"closing the QR window cancels the worker");
        }
        check(new[]{"file:///C:/test.txt","https://name@example.org/","https://example.org/\n","ftp://example.org/","mailto:test@example.org","http://example.org\\next"}.All(t=>QRLink(t)==null),
            "only plain HTTP(S) hosts with no user information or whitespace are eligible");
        ForgetClipboard();
    }
    private async Task TestMemoryImage(Action<bool,string> check,Action<string> say,Action<string> snap,Action<string> click,Func<Func<bool>,Task> until){
        if(!Program.Quiet||Value("Keys")!=0||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        string scratch=Path.Combine(Program.Profile,"QA-clip-"+Guid.NewGuid().ToString("N"));
        string output=Path.Combine(scratch,"original.png");
        byte[] png;
        using(var buffer=new MemoryStream())
        using(var bitmap=new Bitmap(1440,360))
        using(var graphics=Graphics.FromImage(bitmap))
        using(var type=new Font("Arial",110,FontStyle.Bold,GraphicsUnit.Pixel)){
            graphics.Clear(Color.White);graphics.DrawString("SHAREY TEST 2468",type,Brushes.Black,70,84);
            bitmap.Save(buffer,ImageFormat.Png);png=buffer.ToArray();
        }
        int count=Directory.GetFiles(catalog.Root).Length;
        var initial=Size;
        try{
            Directory.CreateDirectory(scratch);Navigate("label");Size=new Size(Px(1110),Px(790));Refresh();
            CheckClipLifetime(png,check);
            string other=Path.Combine(scratch,"replaced.png");
            try{
                File.WriteAllBytes(output,new byte[]{1,2,3,4});
                var stale=PngTarget(output);
                File.WriteAllBytes(other,new byte[]{5,6,7,8});
                File.SetLastWriteTimeUtc(other,File.GetLastWriteTimeUtc(output));
                File.Replace(other,output,null);
                bool refused=false;
                try{SavePng(output,png,stale);}catch(FileNotFoundException){refused=true;}
                check(refused&&File.ReadAllBytes(output).SequenceEqual(new byte[]{5,6,7,8})&&
                    !Directory.EnumerateFiles(scratch,"*.tmp").Any(),
                    "PNG copy never overwrites a newer target with the same timestamp and length during encoding");
                SavePng(output,png,PngTarget(output));
                check(File.ReadAllBytes(output).SequenceEqual(png),"explicit PNG replacement of unchanged destination");
            }finally{
                if(File.Exists(other))File.Delete(other);
                if(File.Exists(output))File.Delete(output);
            }
            var delayed=(byte[])png.Clone();
            simulateListenerFailure=true;
            try{
                var captured=new DateTime(2026,6,1,23,58,42);
                FromMemory(delayed,++fakeSequence,captured);
                check(clipTime==captured&&memoryImage?.Modified==captured,"tray save uses the capture time before the window opened");
                check(!listening&&retryClipboard?.Enabled==true&&memoryImage?.Png==delayed,
                    "notification failure retains the current capture with a temporary retry");
                fakeSequence++;
                await until(()=>retryClipboard==null);
                check(memoryImage==null&&delayed.All(v=>v==0),
                    "retry expires stale PNG bytes and stops without another UI event");
            }finally{simulateListenerFailure=false;ForgetClipboard();}
            await CheckCodeWindow(check,say,until);
            var expected=(byte[])png.Clone();
            FromMemory(png,++fakeSequence);Refresh();
            var shot=memoryImage;long id=ClipId;
            check(shot.Id==id&&ActiveClip(id)==shot&&shot.Png==png&&shot.Width==1440&&shot.Height==360&&
                !shot.SameFile()&&catalog.Find(id)==null,"S11-13 owned bytes and dimensions without catalog entry");
            check(new[]{"clip-open","clip-edit","clip-ocr","clip","clip-more"}.All(name=>spots.Any(s=>s.id==name)),"clipboard preview, edit, OCR and save as");
            snap("clipboard-only");
            using(var viewer=new PhotoViewer(this,shot,null,new List<MediaFile>{shot})){
                memoryViewer=viewer;
                viewer.Show(this);await until(()=>viewer.Loaded);
                check(viewer.Decoded.Pixels<=ViewerFrame.MaxSingle&&viewer.Decoded.A.GetPixel(2,2).ToArgb()==Color.White.ToArgb()&&
                    !viewer.Controls["star"].Visible&&!viewer.Controls["next"].Visible,"WIC renders PNG in place with file actions hidden");
                viewer.HandleKey(Keys.Control|Keys.S);await until(()=>!savingClip);
                check(viewer.Visible&&ActiveClip(id)==shot&&shot.Png==png&&!File.Exists(output),"cancelled save keeps preview and original");
                viewer.HandleKey(Keys.Escape);memoryViewer=null;
            }
            bool mapped=await Task.Run(()=>PV_EditPng(png,png.Length,fakeSequence));
            check(mapped,"native editor decodes PNG from duplicate read-only mapping without a filename");
            check(PV_EditPng(png,png.Length,fakeSequence,ImageTool.Measure)&&PV_EditPng(png,png.Length,fakeSequence,ImageTool.Redact)&&
                !PV_EditPng(png,png.Length,fakeSequence,(ImageTool)3),"mapped clipboard supports only validated startup tools");
            fakeText=null;click("clip-ocr");await until(()=>!readingMemory);
            check(fakeText!=null&&fakeText.Contains("2468"),"real OCR through anonymous pipes, mocked clipboard result");
            fakeText=null;
            var inFlight=ReadMemory(id);fakeSequence++;CheckClipboard();await inFlight;Refresh();
            check(fakeText==null&&memoryImage==null&&shot.Png==null&&png.All(b=>b==0)&&ActiveClip(id)==null&&!spots.Any(s=>s.id=="clip"),
                "clipboard replacement during recognition rejects late text and hides stale preview");
            check(Directory.GetFiles(catalog.Root).Length==count&&Directory.GetFileSystemEntries(scratch).Length==0,
                "no saved screenshot until explicit save");
            FromMemory((byte[])expected.Clone(),++fakeSequence);Refresh();
            testSaveAs=output;click("clip");await until(()=>!savingClip&&File.Exists(output)&&!refreshActive);
            check(File.ReadAllBytes(output).SequenceEqual(expected)&&clipboardFile==output&&memoryImage==null,"Save As preserves PNG bytes without another encoding");
            using(var handle=new FileStream(output,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete)){
                string renamed=Path.Combine(scratch,"held.png");
                File.Move(output,renamed);
                try{
                    File.WriteAllBytes(output,new byte[4096]);
                    check(PV_EditFile(handle.SafeFileHandle,ImageTool.Markup)&&PV_EditFile(handle.SafeFileHandle,ImageTool.Measure)&&
                        PV_EditFile(handle.SafeFileHandle,ImageTool.Redact)&&!PV_EditFile(handle.SafeFileHandle,(ImageTool)3),
                        "editor handoff uses held image after path replacement, typed initial tool selection");
                    using(var wrong=File.OpenRead(output))check(!PV_EditFile(wrong.SafeFileHandle,ImageTool.Markup),"refuses the substituted invalid file");
                }finally{if(File.Exists(output))File.Delete(output);File.Move(renamed,output);}
            }
            var invalid=Enumerable.Repeat((byte)123,33).ToArray();
            fakeSequence++;CheckClipboard();FromMemory(invalid,fakeSequence);
            check(memoryImage==null&&invalid.All(b=>b==0),"reject and erase invalid in-memory header");
            say("Clip bytes="+png.Length+" copied original="+new FileInfo(output).Length);
        }finally{
            fakeText=testSaveAs=null;
            if(memoryViewer!=null){memoryViewer.Dispose();memoryViewer=null;}
            ForgetClipboard();Size=initial;Refresh();
            if(File.Exists(output))File.Delete(output);
            if(Directory.Exists(scratch))Directory.Delete(scratch);
        }
    }
 }
}
#endif
