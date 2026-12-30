using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Only the UI thread owns the cache and the current viewport requests.
    // Two workers decode the exact display sizes, never a second JPEG cache.
    private const long ImageBudget=6L*1024*1024;
    private const int ParallelImages=2;
    private sealed class Tile : IDisposable {
        internal MediaFile file;
        internal Bitmap image;
        internal long last;
        internal long Bytes=>image==null?0L:image.Width*(long)image.Height*4;
        public void Dispose(){image?.Dispose();image=null;}
    }
    private struct TileRequest {
        internal MediaFile file;
        internal int width,height; // raw orientation
        internal Rectangle bounds;
        internal long Bytes=>width*(long)height*4;
    }
    private sealed class ImageJob {
        internal TileRequest request;
        internal CancellationTokenSource token=new CancellationTokenSource();
    }
    private readonly Dictionary<long,Tile> pictures=new Dictionary<long,Tile>();
    private readonly Dictionary<long,ImageJob> pendingPictures=new Dictionary<long,ImageJob>();
    private readonly Dictionary<long,TileRequest> wantedPictures=new Dictionary<long,TileRequest>();
    private readonly List<long> imageOrder=new List<long>();
    private long pictureBytes,pictureTick;
    // On a warm disk a dozen independent completions used to invalidate the
    // entire control tree a dozen times. Merge only finished, visible tiles.
    // Slow decodes cannot hold up the rest of the viewport.
    private Rectangle paintedTiles;
    private System.Windows.Forms.Timer tileTimer;
    private void TileReady(Rectangle bounds){
        if(paintedTiles.IsEmpty)paintedTiles=bounds;
        else paintedTiles=Rectangle.Union(paintedTiles,bounds);
        if(tileTimer==null){
            tileTimer=new System.Windows.Forms.Timer{Interval=15};
            tileTimer.Tick+=(s,e)=>FlushTiles();
        }
        if(!tileTimer.Enabled)tileTimer.Start();
    }
    private void FlushTiles(){
        tileTimer?.Stop();
        if(!paintedTiles.IsEmpty&&ready&&!closing)Invalidate(paintedTiles);
        paintedTiles=Rectangle.Empty;
    }
    private void ForgetPicture(long id){
        if(!pictures.TryGetValue(id,out var tile))return;
        pictures.Remove(id);pictureBytes-=tile.Bytes;tile.Dispose();
    }
    private void DropPictures(){
        galleryLabels.Clear();nextLabels.Clear();
        tileTimer?.Dispose();tileTimer=null;paintedTiles=Rectangle.Empty;
        foreach(var job in pendingPictures.Values)job.token.Cancel();
        // A native decode can finish only after its blocking read returns.
        // Keep cancelled slots occupied until DecodePicture removes its job.
        wantedPictures.Clear();imageOrder.Clear();
        foreach(var tile in pictures.Values)tile.Dispose();
        pictures.Clear();pictureBytes=0;
    }
    private void DropStalePictures(){
        galleryLabels.Clear();nextLabels.Clear();
        List<long> changed=null;
        foreach(var item in pictures){
            // A failed video stays a placeholder until its identity changes.
            // F5 / Ctrl+R re-inspects all files, including unchanged ones.
            if((item.Value.image==null&&item.Value.file.Type!="mp4")||catalog.Find(item.Key)!=item.Value.file)
                (changed??(changed=new List<long>())).Add(item.Key);
        }
        if(changed!=null)foreach(long id in changed)ForgetPicture(id);
    }
    private void BeginPictures(){
        pictureTick++;
        wantedPictures.Clear();imageOrder.Clear();
    }
    private static bool FitImage(MediaFile file){
        double aspect=file.DisplayWidth/(double)Math.Max(1,file.DisplayHeight);
        return aspect<1.15||aspect>2.20;
    }
    private void Picture(MediaFile file,Rectangle r){
        if(!content.IntersectsWith(r)||r.Width<2||r.Height<2)return;
        Box(r,9,c.card,c.line);
        var b=D(r);
        bool fit=FitImage(file);
        int originalWidth=Math.Max(1,file.DisplayWidth),originalHeight=Math.Max(1,file.DisplayHeight);
        double x=b.Width/(double)originalWidth,y=b.Height/(double)originalHeight;
        double factor=Math.Min(fit?Math.Min(x,y):Math.Max(x,y),1d);
        factor=Math.Min(factor,512d/Math.Max(originalWidth,originalHeight));
        int width=Math.Max(1,(int)Math.Ceiling(file.Width*factor));
        int height=Math.Max(1,(int)Math.Ceiling(file.Height*factor));
        var request=new TileRequest{file=file,width=width,height=height,bounds=b};
        if(!wantedPictures.TryGetValue(file.Id,out var prior)){
            imageOrder.Add(file.Id);wantedPictures.Add(file.Id,request);
        }else{
            request.bounds=Rectangle.Union(b,prior.bounds);
            if(prior.width>width||prior.height>height){request.width=prior.width;request.height=prior.height;}
            wantedPictures[file.Id]=request;
        }
        if(!pictures.TryGetValue(file.Id,out var tile)||tile.file!=file){
            if(file.Type!=null&&r.Width>=24&&r.Height>=24&&Painting(r))
                IconAt(file.Type=="mp4"?"record":"tool-image",r.X+r.Width/2-8,r.Y+r.Height/2-8);
            return;
        }
        tile.last=pictureTick;
        if(!Painting(r))return;
        var image=tile.image;
        if(image==null){
            IconAt(file.Type=="mp4"?"record":"tool-image",r.X+r.Width/2-8,r.Y+r.Height/2-8);return;
        }
        var save=canvas.Save();
        using(var path=ContentPath(r,9))canvas.SetClip(path,CombineMode.Intersect);
        double ax=b.Width/(double)image.Width,ay=b.Height/(double)image.Height;
        double ratio=fit?Math.Min(ax,ay):Math.Max(ax,ay);
        int w=Math.Max(1,(int)Math.Round(image.Width*ratio)),h=Math.Max(1,(int)Math.Round(image.Height*ratio));
        var area=new Rectangle(b.X+(b.Width-w)/2,b.Y+(b.Height-h)/2,w,h);
        if(image.Width==w&&image.Height==h)canvas.DrawImageUnscaled(image,area.X,area.Y);
        else canvas.DrawImage(image,area);
        canvas.Restore(save);
    }
    private void EndPictures(){
        long wantedBytes=0;
        foreach(var entry in wantedPictures.Values)wantedBytes+=entry.Bytes;
        // Allow an entire very large or dense viewport to fit in the budget.
        if(wantedBytes>ImageBudget*.80){
            double ratio=Math.Sqrt(ImageBudget*.80/wantedBytes);
            foreach(long id in imageOrder){
                var plan=wantedPictures[id];
                plan.width=Math.Max(1,(int)(plan.width*ratio));
                plan.height=Math.Max(1,(int)(plan.height*ratio));
                wantedPictures[id]=plan;
            }
        }
        foreach(var pair in pendingPictures)
            if(!wantedPictures.TryGetValue(pair.Key,out var request)||request.file!=pair.Value.request.file)
                pair.Value.token.Cancel();
        TrimPictures();
        StartPictures();
    }
    private void TrimPictures(){
        long budget=page=="gallery"?ImageBudget:512*1024;
        while(pictureBytes>budget||pictures.Count>Math.Max(44,imageOrder.Count)){
            long evict=0,age=long.MaxValue;
            foreach(var pair in pictures){
                if(pair.Value.last>=age||wantedPictures.ContainsKey(pair.Key))continue;
                age=pair.Value.last;evict=pair.Key;
            }
            if(evict==0)break;
            ForgetPicture(evict);
        }
    }
    private bool GoodSize(Tile t,TileRequest req){
        if(t.file!=req.file)return false;
        if(t.image==null)return true;
        int rawWidth=t.file.Orientation>=5?t.image.Height:t.image.Width;
        int rawHeight=t.file.Orientation>=5?t.image.Width:t.image.Height;
        return rawWidth>=req.width*.91&&rawHeight>=req.height*.91&&(t.Bytes<=req.Bytes*1.25||page=="label"&&t.Bytes<=512*1024);
    }
    private void StartPictures(){
        if(!ready||closing)return;
        foreach(long id in imageOrder){
            if(pendingPictures.Count>=ParallelImages)return;
            if(pendingPictures.ContainsKey(id))continue;
            var request=wantedPictures[id];
            if(pictures.TryGetValue(id,out var tile)&&GoodSize(tile,request))continue;
            if(catalog.Find(id)!=request.file)continue;
            var job=new ImageJob{request=request};
            pendingPictures.Add(id,job);
            DecodePicture(job);
        }
    }
    private async void DecodePicture(ImageJob job){
        var req=job.request;
        var stop=job.token.Token;
        long id=req.file.Id;
        Bitmap image=null;
        try{
            try{
                image=await Task.Run(()=>NativeImage.Read(req.file,req.width,req.height,stop),stop);
            }catch(OperationCanceledException)when(stop.IsCancellationRequested){return;}
            catch(Exception e){
                // A decoder deadline is not a viewport cancellation. Record the
                // failed attempt before StartPictures can enqueue the same tile.
                if(!(e is OperationCanceledException||e is IOException||e is InvalidDataException||
                     e is UnauthorizedAccessException||e is ArgumentException||e is ExternalException||e is OutOfMemoryException))
                    Program.Log(e);
            }
            if(!ready||closing||stop.IsCancellationRequested||!wantedPictures.TryGetValue(id,out var current)||
               current.file!=req.file||catalog.Find(id)!=req.file)return;
            ForgetPicture(id);
            var tile=new Tile{file=req.file,image=image,last=pictureTick};
            pictures.Add(id,tile);pictureBytes+=tile.Bytes;image=null;
            TrimPictures();
            TileReady(current.bounds);
        }catch(Exception e){Program.Log(e);}
        finally{
            image?.Dispose();
            if(pendingPictures.TryGetValue(id,out var running)&&running==job)pendingPictures.Remove(id);
            job.token.Dispose();
            if(!closing&&ready){
                StartPictures();
                if(pendingPictures.Count==0&&!paintedTiles.IsEmpty)FlushTiles();
            }
        }
    }
 }
}
