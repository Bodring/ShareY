using System;
using System.Collections.Specialized;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // A click still selects on mouse-up. A drag that starts on an item
    // already selected exports the entire selection, in display order.
    private sealed class FileGesture {
        internal MediaFile origin;
        internal Rectangle threshold;
        internal bool gallery,started;
        internal string id;
    }
    private volatile FileGesture fileGesture;
    private string dropBucket,acceptedBucket;
    private MediaFile[] outgoing;
    private const DragDropEffects fileEffects=DragDropEffects.Copy;
#if PREVIEW_TEST
    private Action<DataObject,DragDropEffects> testFileDrag;
    private Task testTransferGate;
#endif
    private void ArmFileDrag(Spot spot,MouseEventArgs e){
        fileGesture=null;
        var file=spot?.media??spot?.export;
        if(file==null||!spot.enabled||e.Clicks!=1||!historyEnabled||runningBatch||recycling||outgoing!=null)return;
        Size size=SystemInformation.DragSize;
        fileGesture=new FileGesture{origin=file,id=spot.id,gallery=spot.media!=null,
            threshold=R(e.X-size.Width/2,e.Y-size.Height/2,Math.Max(1,size.Width),Math.Max(1,size.Height))};
        Capture=true;
    }
    private bool TryFileDrag(MouseEventArgs e){
        var pending=fileGesture;
        if((e.Button&MouseButtons.Left)==0||!Capture){
            fileGesture=null;pressed=null;return false;
        }
        if(pending.started)return true;
        if(pending.id!=pressed||pending.threshold.Contains(e.Location))return false;
        pending.started=true;
        pressed=null;CancelHint();ChangeHover(null);
        if(pending.gallery&&!selectedFiles.Contains(pending.origin.Id))SelectFile(pending.origin,Keys.None);
        var items=pending.gallery?Selection():new[]{pending.origin};
        Invalidate();
        Guard(()=>DragFiles(pending,items));
        return true;
    }
    // Validate before handing paths to OLE. No image decoding, temporary
    // file, clipboard write or post-drop deletion is involved.
    private async Task<DataObject> TransferData(MediaFile[] items,bool paths,FileGesture pending=null){
        if(items.Length==0)return null;
        int revision=catalog.Revision;
#if PREVIEW_TEST
        if(Program.Quiet&&testTransferGate!=null)await testTransferGate;
#endif
        await Task.Run(()=>{
            foreach(var f in items){
                if(revision!=catalog.Revision||pending!=null&&pending!=fileGesture)return;
                if(catalog.Find(f.Id)!=f||!f.SameFile())throw new FileNotFoundException();
            }
        });
        if(!ready||closing||!historyEnabled||revision!=catalog.Revision||pending!=null&&pending!=fileGesture)return null;
        if(!paths)return FileDropData(items);
        var data=new DataObject();
        data.SetText(string.Join(Environment.NewLine,items.Select(f=>f.Path)),TextDataFormat.UnicodeText);
        return data;
    }
    private static DataObject FileDropData(MediaFile[] items){
        var data=new DataObject();var files=new StringCollection();
        files.AddRange(items.Select(f=>f.Path).ToArray());
        data.SetFileDropList(files);
        return data;
    }
    private async Task DragFiles(FileGesture pending,MediaFile[] items){
        try{
            var data=await TransferData(items,false,pending);
            if(data==null||!Capture||fileGesture!=pending||runningBatch||recycling||modalDepth!=0)return;
            if(!spots.Any(s=>s.id==pending.id&&(s.media??s.export)==pending.origin))return;
            if(pending.gallery&&(!GalleryScope||!items.Contains(pending.origin)||!items.SequenceEqual(Selection())))return;
            if(!Program.Quiet&&(MouseButtons&MouseButtons.Left)==0)return;
            fileGesture=null;Capture=false;
            outgoing=items;acceptedBucket=null;
            bool allow=AllowDrop;
            string bucket;
            try{
                if(pending.gallery)AllowDrop=true;
#if PREVIEW_TEST
                if(Program.Quiet)testFileDrag?.Invoke(data,fileEffects);
                else
#endif
                DoDragDrop(data,fileEffects);
                bucket=acceptedBucket;
            }finally{
                outgoing=null;acceptedBucket=null;DropHighlight(null);
                if(!IsDisposed)AllowDrop=allow;
            }
            if(closing||!ready||!historyEnabled||!GalleryScope||bucket==null)return;
            if(bucket=="tab-1")Mark(items,0,true);
            else AddToAlbum(items,bucket);
        }finally{
            if(fileGesture==pending){
                fileGesture=null;
                if(!IsDisposed)Capture=false;
            }
            if(ready&&!IsDisposed)Invalidate();
        }
    }
    private void DropHighlight(string next){
        if(next==dropBucket)return;
        dropBucket=next;
        if(!IsDisposed)Invalidate();
    }
    private void TrackDrop(DragEventArgs e){
        string id=null;
        if(outgoing!=null&&GalleryScope&&ready&&historyEnabled&&!closing&&!library.Damaged&&!drawer&&
           (e.AllowedEffect&DragDropEffects.Copy)!=0){
            var p=Logical(PointToClient(new Point(e.X,e.Y)));
            string hit=At(p)?.id;
            if(hit=="tab-1"||hit=="tab-2")id=hit;
        }
        e.Effect=id==null?DragDropEffects.None:DragDropEffects.Copy;DropHighlight(id);
    }
    protected override void OnDragEnter(DragEventArgs e){base.OnDragEnter(e);TrackDrop(e);}
    protected override void OnDragOver(DragEventArgs e){base.OnDragOver(e);TrackDrop(e);}
    protected override void OnDragLeave(EventArgs e){DropHighlight(null);base.OnDragLeave(e);}
    protected override void OnDragDrop(DragEventArgs e){
        base.OnDragDrop(e);
        TrackDrop(e);
        // Open menus only after the native drag loop has unwound.
        acceptedBucket=dropBucket;DropHighlight(null);
    }
 }
}
