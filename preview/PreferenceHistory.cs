using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // A short, per-page history of ordinary numeric controls. Never capture
    // destinations, keys, automatic jobs, microphone state, secrets or paths.
    private static class SafeChoices {
        internal static readonly (string key,int value)[] Region={
            ("FinishOnRelease",1),("SpaceText",0),("FrameRatio",0),("RegionDim",20),
            ("Cursor",0),("Magnifier",1),("LoupeZoom",8),("LoupeGrid",1),("Detect",1),("Shadow",1),
            ("AutoMoveToolbar",1),("FrameButtons",0),("Compact",0),("ToolbarLinked",1),("Toolbar",100),
            ("KeepWarm",1),("WarmSeconds",0)};
        internal static readonly (string key,int value)[] After={
            ("ShowPreview",0),("PreviewCorner",0),("PreviewWidth",300),("PreviewSeconds",5),
            ("PreviewCompact",1),("PreviewDoubleClick",0),("CaptureSound",1),("ActionSound",1)};
        internal static readonly (string key,int value)[] Names={
            ("FileNoApp",0),("FileDate",0),("FileTime",0),("FileRandom",0),("FileJoin",0),("FileDir",0)};
        internal static readonly (string key,int value)[] Colors={("PickerFormat",0),("HDR",1),("HDRForce",0)};
        internal static readonly (string key,int value)[] Other={("CaptureDelay",0),("HideCaptureTips",0),
            ("RecordDelay",0),("RecordPointer",0),("RecordBorder",1),("RecordDim",1),("UseHEVC",0),("ClickRings",0)};
        internal static readonly Dictionary<string,int> Known=Region.Concat(After).Concat(Names).Concat(Colors).Concat(Other)
            .ToDictionary(item=>item.key,item=>item.value);
    }
    private static (string key,int value)[] PageValues(string section){
        switch(section){
            case "region":return SafeChoices.Region;
            case "after":return SafeChoices.After;
            case "files":return SafeChoices.Names;
            case "colors":return SafeChoices.Colors;
            default:return null;
        }
    }
    private sealed class PreferenceEdit {
        internal int id;
        internal bool local,undo,section;
        internal readonly Dictionary<string,int> before=new Dictionary<string,int>(),after=new Dictionary<string,int>();
    }
    private readonly List<PreferenceEdit> changes=new List<PreferenceEdit>();
    private PreferenceEdit pendingEdit;
    private bool undoPrompt;
    private void ForgetEdits(){
        changes.Clear();pendingEdit=null;
        if(undoPrompt){notice="";noticeTimer?.Stop();undoPrompt=false;}
    }
    private void KeepEdit(PreferenceEdit edit){
        if(changes.Count==16)changes.RemoveAt(0);
        changes.Add(edit);
        Notice(T("Изменения сохранены"));
        undoPrompt=true;
    }
    private void TrackEdit(int id,(string key,int value)[] pairs,bool undo,bool section){
        if(!ready||page=="gallery"||look!=null||outputDraft!=null||search.Focused||
           !pairs.All(item=>SafeChoices.Known.ContainsKey(item.key)&&config.ContainsKey(item.key))){
            ForgetEdits();return;
        }
        if(undo){pendingEdit=new PreferenceEdit{id=id,undo=true};return;}
        // Rapid keyboard repeats can be in flight simultaneously. Preserve the
        // value at the start of the burst and wait for the last acknowledgement.
        var item=pendingEdit;
        if(item==null||item.undo)item=new PreferenceEdit();
        item.id=id;item.section=section;
        foreach(var row in pairs){
            if(!item.before.ContainsKey(row.key))item.before.Add(row.key,Value(row.key));
            item.after[row.key]=row.value;
        }
        pendingEdit=item;
        if(undoPrompt){notice="";undoPrompt=false;noticeTimer?.Stop();}
    }
    private void EditResult(int id,bool ok){
        if(pendingEdit==null||pendingEdit.id!=id)return;
        var edit=pendingEdit;pendingEdit=null;
        if(!ok||!ready){ForgetEdits();return;}
        if(edit.undo){
            if(changes.Count>0)changes.RemoveAt(changes.Count-1);
            Notice(T("Изменение отменено"));return;
        }
        if(edit.after.Any(pair=>Value(pair.Key)!=pair.Value)){ForgetEdits();return;}
        if(edit.after.Any(pair=>edit.before[pair.Key]!=pair.Value))KeepEdit(edit);
    }
    private void UndoPreference(){
        if(changes.Count==0||pendingEdit!=null||!ready)return;
        var edit=changes[changes.Count-1];
        if(edit.local){
            if(mouseHints==(GalleryProfile.ReadSafe(HintsFile,Encoding.ASCII,8)!="0")&&mouseHints==(edit.after["hints"]!=0)){
                SetHints(!mouseHints);
                changes.RemoveAt(changes.Count-1);
                Notice(T("Изменение отменено"));return;
            }
        }else{
            var saved=ReadOptions();
            if(edit.after.All(p=>Value(p.Key)==p.Value&&saved.TryGetValue(p.Key,out string s)&&int.TryParse(s,out int n)&&n==p.Value)){
                WriteChoices(edit.before.Select(p=>(p.Key,p.Value)).ToArray(),true);return;
            }
        }
        ForgetEdits();LoadOptions(true);Notice(T("Настройки уже изменились."));
    }
    private void ResetPreferences(){
        if(pendingEdit!=null)return;
        var defaults=PageValues(page);
        if(defaults==null)return;
        if(changes.Count>0&&changes[changes.Count-1].section){UndoPreference();return;}
        var changed=defaults.Where(p=>Value(p.key)!=p.value).ToArray();
        if(changed.Length>0)WriteChoices(changed,false,true);
    }
    private int ResetButton(int right,int y,int w){
        var defaults=PageValues(page);
        if(defaults==null)return 0;
        bool undo=changes.Count!=0&&changes[changes.Count-1].section;
        if(!undo&&!defaults.Any(p=>Value(p.key)!=p.value))return 0;
        string caption=undo?"Отменить сброс":page=="files"?"Сбросить шаблон":"Сбросить раздел";
        int width=Math.Min(w/2-6,Measure(T(caption),13)+47);
        if(w-width<248||width<115)width=36;
        var r=R(right-width,y,width,35);
        if(width==36){Button("reset-section",r,T(caption),ResetPreferences,c.button,null,pendingEdit==null);IconAt("refresh",r.X+10,y+9);}
        else Command("reset-section",r,"refresh",caption,ResetPreferences,pendingEdit==null,size:13);
        return width+7;
    }
    private bool RowMenu(Spot target){
        if(target==null||!target.enabled||target.section||!target.body||drawer||outputDraft!=null||look!=null||page=="gallery")return false;
        string id=target.id;
        string key=id.StartsWith("number-",StringComparison.Ordinal)?id.Substring(7):
            id=="mouse-hints"?"hints":id=="capture-hints"?"HideCaptureTips":id=="mode"||id.StartsWith("mode-")?"FinishOnRelease":
            id=="delay"?"CaptureDelay":id=="cursor"?"Cursor":id.StartsWith("corner-")?"PreviewCorner":
            id.StartsWith("FrameRatio-")?"FrameRatio":
            id.StartsWith("preview-size-")?"PreviewWidth":id.StartsWith("hdr-state-")?"HDR":id;
        bool reset=key=="hints"?!mouseHints:SafeChoices.Known.TryGetValue(key,out int standard)&&(Value(key)!=standard||key=="HDR"&&Value("HDRForce")!=0);
        if(!reset||pendingEdit!=null)return false;
        string origin=page;
        void Reset(){
            if(origin!=page||!ready||pendingEdit!=null)return;
            if(key=="hints"){if(!mouseHints)ToggleHints();}
            else if(key=="HDR")Apply(("HDR",1),("HDRForce",0));
            else Apply((key,SafeChoices.Known[key]));
        }
        MenuAt(id,("Сбросить параметр",Reset));
        return true;
    }
    private bool PreferenceKeys(Keys key){
        if(search.Focused||drawer||activeRange!=null||look!=null||outputDraft!=null||page=="gallery")return false;
        try{
            if(key==(Keys.Control|Keys.Z)&&changes.Count!=0){UndoPreference();return true;}
            if(key==Keys.Apps||key==(Keys.Shift|Keys.F10))return RowMenu(spots.Find(s=>s.id==focusId));
        }catch(Exception e){Problem(e);return true;}
        return false;
    }
 }
}
