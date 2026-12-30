using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private PrivateTypeface typeface,headingFace;
    private string typeKey;
    private void ResetType(){
        headingFace?.Dispose();headingFace=null;
        typeface?.Dispose();typeface=null;typeKey=null;
    }
    private void SyncType(){
        int index=Value("FontIndex",11);
        string hash=look!=null?look.Shown["BodyFontSHA256"]:Option("BodyFontSHA256",null);
        string path=hash!=null&&look!=null&&!look.before&&hash==look.fontHash?look.fontFile:null;
        int title=Value("HeadingFontIndex",-1);
        string titleHash=look!=null?look.Shown["HeadingFontSHA256"]:Option("HeadingFontSHA256",null);
        bool separate=titleHash!=null?titleHash!=hash:title>=0&&(title!=index||hash!=null);
        var key=index+"|"+hash+"|"+path+"|"+title+"|"+titleHash;
        if(typeKey==key)return;
        ResetDrawing();ResetType();
        typeface=new PrivateTypeface(index,path??FontPath(hash),hash);
        if(separate)headingFace=new PrivateTypeface(title,FontPath(titleHash),titleHash);
        typeKey=key;
    }
    private async Task TryFont(Appearance edit,string path){
        var lease=OpenFont(path,null);
        try{
            var fields=(await LookRequest(4,path)).Split('\n');
            if(edit!=look)return;
            if(fields.Length!=4||fields[1].Length!=64)throw new InvalidDataException();
            edit.DropFont();edit.fontFile=path;edit.fontHash=fields[1];edit.fontName=fields[0];
            edit.fontLease=lease;lease=null;
            var doc=edit.work;
            doc.Set("FontIndex",0);doc.Set("HeadingFontIndex",-1);
            doc["BodyFontSHA256"]=doc["HeadingFontSHA256"]=edit.fontHash;
            ShowLook();
        }finally{lease?.Dispose();}
    }
    private void PickFont(){
        using(var d=new OpenFileDialog{Title=T("Добавить шрифт"),Filter="TrueType / OpenType|*.ttf;*.otf",
            DereferenceLinks=false,RestoreDirectory=true,CheckFileExists=true}){
            if(d.ShowDialog(this)!=DialogResult.OK)return;
            string file=d.FileName;
            LookAction(async edit=>{
                try{await TryFont(edit,file);}
                catch(InvalidDataException){throw new ApplicationException("Выберите локальный шрифт TTF или OTF до 16 МБ.");}
            });
        }
    }
    private void FontMenu(){
        var menu=new List<(string,Action,bool)>();
        foreach(int index in fontChoices)
            menu.Add((familyNames[index],()=>ChangeLook("FontIndex",index),Value("FontIndex")==index&&look.work["BodyFontSHA256"]==null));
        var root=Path.Combine(Program.Profile,"Fonts");
        if(Directory.Exists(root)){
            LocalAsset.Check(root,true);
            foreach(var file in Directory.EnumerateFiles(root).Take(128)){
                var name=Path.GetFileNameWithoutExtension(file);
                if(name.Length<73||name[64]!='_'||!name.Take(64).All(Uri.IsHexDigit))continue;
                menu.Add((name.Substring(72),()=>LookAction(e=>TryFont(e,file)),look.work["BodyFontSHA256"]==name.Substring(0,64)));
            }
        }
        menu.Add((T("Добавить шрифт")+"…",PickFont,false));
        MenuAt("font",menu);
    }
 }
}
