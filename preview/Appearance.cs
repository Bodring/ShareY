using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Drawing;
using System.Windows.Forms;
using System.Collections.Generic;
using System.Threading.Tasks;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // The live editor keeps an independent document. Only the explicit save
    // request can update the settings used by capture, tray and editor.
    private sealed class Appearance {
        internal ThemeDocument original,work;
        internal int oldPack,pack,returnScroll,title;
        internal bool tone;
        internal bool linked,preview,before;
        internal SavedPalette[] saved=Array.Empty<SavedPalette>();
        internal int paletteRequest;
        internal string activeFile;
        internal SidebarLayout oldNavigation,navigation;
        internal bool resetNavigation;
        internal string fontFile,fontHash,fontName,iconFile;
        internal string[] missing;
        internal int matched;
        internal FileStream fontLease;
        internal ThemeDocument Shown=>before?original:work;
        internal int Pack=>before?oldPack:pack;
        internal string Custom=>Pack==2&&!before?iconFile:null;
        internal void Set(ThemeDocument doc){
            work=doc;linked=doc.Linked;activeFile=null;
            if(doc["BodyFontSHA256"]!=fontHash)DropFont();
        }
        internal void DropFont(){
            fontLease?.Dispose();fontLease=null;fontFile=fontHash=fontName=null;
        }
        internal void DropPack(){
            RemoveTemporary(iconFile);iconFile=null;missing=null;matched=0;
        }
    }
    private static void RemoveTemporary(string file){
        if(file==null)return;
        try{File.Delete(file);}catch(Exception ex){Program.Log(ex);}
    }
    private Appearance look;
    private int lookTicket,lookEpoch;
    private bool lookPending,lookSaving;
    private TaskCompletionSource<string> lookReply;
    private bool LookPage=>page=="look"&&draft.Length==0;
    private bool Editing=>LookPage&&look!=null&&!look.preview;
    private int LookFooter=>Math.Max(thin?60:64,FieldHeight+2*(RowSpace()+3));
    private async Task<string> LookRequest(int mode,string text=null,int icons=-1){
        if(lookReply!=null||closing)throw new InvalidOperationException();
        var response=new TaskCompletionSource<string>(TaskCreationOptions.RunContinuationsAsynchronously);
        lookReply=response;lookTicket=++changeId;
        try{
            if(!Program.Send(Op.Look,lookTicket,mode,(IntPtr)(icons+1),text))throw new IOException();
            // Reads can be abandoned. A write must be acknowledged before its
            // corresponding files can be rolled forward or rolled back.
            if(mode!=2&&mode!=5&&await Task.WhenAny(response.Task,Task.Delay(10000))!=response.Task)throw new TimeoutException();
            return await response.Task;
        }finally{if(lookReply==response)lookReply=null;}
    }
    private void CompleteLook(int ticket,int error,string reply){
        if(ticket!=lookTicket||lookReply==null)return;
        if(error==0)lookReply.TrySetResult(reply);
        else if(error==2)lookReply.TrySetException(new IOException());
        else lookReply.TrySetException(new InvalidDataException());
    }
    // The native side follows Windows while the preview is open or in
    // the tray. Keep the shell's in-memory palette in step without writing
    // the user's INI or switching a manually selected colour mode.
    private static void MatchPalette(Dictionary<string,string> options,bool day){
        if(options==null||!options.TryGetValue("Mode",out var mode)||mode!="0")return;
        string side=day?"1":"2";
        if(options.TryGetValue("PaletteSide",out var prior)&&(prior=="1"||prior=="2")&&prior!=side){
            foreach(var key in new[]{"Theme","Background","Foreground","Accent"}){
                if(!options.TryGetValue(key,out var current))continue;
                options[key]=options.TryGetValue("Other"+key,out var other)?other:
                    key=="Theme"?current:ThemeDocument.Automatic.ToString(System.Globalization.CultureInfo.InvariantCulture);
                options["Other"+key]=current;
            }
        }
        options["PaletteSide"]=side;
    }
    private void SyncSystemPalette(bool day){
        MatchPalette(config,day);
        if(look!=null&&!lookSaving){
            if(look.original.Get("Mode")==0)look.original.SwitchMode(0,day);
            if(look.work.Get("Mode")==0)look.work.SwitchMode(0,day);
        }
        if(Value("Mode")==0&&c!=null&&c.light!=day)Configure();
    }
    private void BeginLook(){
        if(!ready||page!="look"||look!=null||lookPending||lookSaving)return;
        int epoch=++lookEpoch;
        Guard(async ()=>{
            lookPending=true;
            try{
                var doc=ThemeDocument.Parse(await LookRequest(0));
                if(epoch!=lookEpoch||page!="look"||closing)return;
                look=new Appearance{oldPack=pack,pack=pack,title=savedTitle,tone=savedTone,original=doc,oldNavigation=layout};
                look.Set(doc.Copy());
                RefreshSavedPalettes(true);
            }finally{
                lookPending=false;
                if(ready){Invalidate();if(epoch!=lookEpoch)BeginLook();else RestoreSearchFocus();}
            }
        });
    }
    private void ShowLook(){
        if(look==null)return;
        if(look.navigation!=null){layout=look.before?look.oldNavigation:look.navigation;UpdateNavigation();}
        if(ready)Configure();
    }
    private void EndLook(bool commit){
        pendingSetting=null;lookEpoch++;
        var edit=look;look=null;
        if(edit==null)return;
        if(!commit&&edit.navigation!=null&&ready){layout=edit.oldNavigation;UpdateNavigation();}
        if(ready){
            SetWindowZoom(Value("Scale",100),commit?"apply":"cancel");
            Configure();
        }else trialBounds=null;
        edit.DropFont();edit.DropPack();
    }
    private void SetBefore(bool before){
        if(look==null||look.before==before||lookPending||lookSaving)return;
        look.before=before;ShowLook();
    }
    private void ToggleDemo(){
        if(look==null||lookPending||lookSaving)return;
        SetBefore(false);
        if(!look.preview)look.returnScroll=scroll;
        look.preview=!look.preview;scroll=look.preview?0:look.returnScroll;
        focusId=look.preview?"demo-back":"demo";hoverId=pressed=null;Invalidate();
    }
    private void ChangeLook(string key,int value){
        if(look==null||look.before||lookSaving||lookPending)return;
        var doc=look.work;
        if(key=="Mode")doc.SwitchMode(value,value==1||value==0&&SystemDay);
        else{
            doc.Set(key,value);
            if(key=="Theme")doc.ResetColors();
            if(key=="Theme"||key=="Accent")look.activeFile=null;
            if(key=="FontIndex"){
                look.DropFont();doc["BodyFontSHA256"]=doc["HeadingFontSHA256"]=null;
                doc.Set("HeadingFontIndex",value);
            }
        }
        if(look.linked)doc.Pair(true);
        ShowLook();
    }
    private void LinkPalettes(){
        look.linked=!look.linked;
        look.work.Pair(look.linked);
        if(look.activeFile!=null&&!look.saved.Any(s=>s.path==look.activeFile&&s.Matches(look.work)))look.activeFile=null;
        ShowLook();
    }
    private void DefaultLook(){
        var doc=look.original.Copy();
        foreach(string k in doc.Keys.ToArray())if(!basicLookKeys.Contains(k))doc[k]=null;
        doc.AsStandard();
        doc.Set("Theme",14);doc.Set("Mode",0);doc.Set("PaletteSide",SystemDay?1:2);
        doc.Set("Radius",-1);doc.Set("Scale",100);doc.ResetColors();doc.Pair(true);
        doc.Set("FontIndex",11);doc.Set("HeadingFontIndex",11);doc.Set("Style",0);
        doc.Set("CaptionButtons",0);doc.Set("BarHeight",40);doc.Set("ButtonSize",16);
        doc.Set("ToolbarLinked",1);doc.Set("Toolbar",100);doc.Set("Compact",0);
        doc.Set("ShowLogo",1);doc.Set("ShowTitle",1);doc.Set("LeftButtons",0);doc.Set("CenterTitle",0);
        look.Set(doc);look.pack=0;look.title=0;look.tone=false;look.DropPack();
        ShowLook();
    }
    private static readonly string[] basicLookKeys={"Theme","Mode","PaletteSide","Radius","Scale","FontIndex","HeadingFontIndex",
        "Style","CaptionButtons","BarHeight","ButtonSize","ToolbarLinked","Toolbar","Compact","ShowLogo","ShowTitle","LeftButtons","CenterTitle"};
    private void LookAction(Func<Appearance,Task> action){
        if(look==null||lookPending||lookSaving||look.before)return;
        var edit=look;
        Guard(async ()=>{
            lookPending=true;Invalidate();
            try{await action(edit);}
            finally{lookPending=false;if(ready){Invalidate();BeginLook();RestoreSearchFocus();}}
        });
    }
    private async Task SaveLook(Appearance edit){
        lookSaving=true;
        string previous=null,staged=edit.Custom;
        bool saved=false,frameChanged=false,replaced=false,navigationChanged=false;
        bool originalLayout=File.Exists(LayoutFile);
        try{
            string outgoing=edit.work.Encode();
            string result=await LookRequest(1,outgoing);
            if(edit.fontFile!=null){
                if(edit.fontLease==null)edit.fontLease=OpenFont(edit.fontFile,edit.fontHash);
                var reply=(await LookRequest(5,edit.fontFile)).Split('\n');
                if(reply.Length!=4||reply[1]!=edit.fontHash)throw new InvalidDataException();
                result=await LookRequest(1,outgoing);
            }
            foreach(string key in new[]{"BodyFontSHA256","HeadingFontSHA256"})
                if(edit.work[key]!=null&&ThemeDocument.Parse(result)[key]!=edit.work[key])throw new InvalidDataException();
            if(edit.title!=savedTitle||edit.tone!=savedTone){
                WriteFrameStyle(edit.title,edit.tone);frameChanged=true;
            }
            if(staged!=null){
                LocalAsset.Check(staged,false);
                if(File.Exists(ActivePack)){
                    LocalAsset.Check(ActivePack,false);
                    previous=TempPack();
                    File.Replace(staged,ActivePack,previous);
                }else File.Move(staged,ActivePack);
                replaced=true;
            }
            if(edit.navigation!=null){
                SaveNavigation(edit.navigation,edit.resetNavigation);
                navigationChanged=true;
            }
            await LookRequest(2,result,edit.pack==edit.oldPack&&!replaced?-1:edit.pack);
            saved=true;savedTitle=edit.title;savedTone=edit.tone;
            if(replaced){edit.iconFile=null;RemoveTemporary(previous);}
            LoadOptions();EndLook(true);
        }finally{
            try{
                if(!saved){
                    if(navigationChanged){
                        SaveNavigation(edit.oldNavigation,!originalLayout);
                        layout=edit.navigation;UpdateNavigation();
                    }
                    if(replaced){
                        if(previous!=null)File.Replace(previous,ActivePack,staged);
                        else File.Move(ActivePack,staged);
                    }
                    if(frameChanged)WriteFrameStyle(savedTitle,savedTone);
                }
            }finally{lookSaving=false;}
        }
        Navigate("settings");Notice(T("Оформление сохранено"));
    }
 }
}
