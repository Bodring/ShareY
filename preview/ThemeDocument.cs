using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;

namespace ShareYPreview {
 // The native codec is authoritative for ranges, required fields and format
 // versions. This small document keeps a reversible preview of the same values.
 internal sealed class ThemeDocument {
    private readonly Dictionary<string,string> values=new Dictionary<string,string>(StringComparer.Ordinal);
    private string header;
    private static readonly string[] palette={"Theme","Background","Foreground","Accent"};
    internal const int Automatic=16777216;
    internal IEnumerable<string> Keys=>values.Keys;
    internal string this[string key]{
        get=>values.TryGetValue(key,out var s)?s:null;
        set{if(value==null)values.Remove(key);else values[key]=value;}
    }
    internal bool Number(string key,out int v)=>int.TryParse(this[key],NumberStyles.AllowLeadingSign,CultureInfo.InvariantCulture,out v);
    internal int Get(string key,int fallback=0)=>Number(key,out var v)?v:fallback;
    internal void Set(string key,int v){
        if((key=="RaisedButtons"||key=="FillOnly")&&v==0)this[key]=null;
        else this[key]=v.ToString(CultureInfo.InvariantCulture);
    }
    internal void AsStandard(){header="[ShareY.Appearance.v2]";}
    internal ThemeDocument Copy(){
        var doc=new ThemeDocument{header=header};
        foreach(var entry in values)doc.values.Add(entry.Key,entry.Value);
        return doc;
    }
    internal string Encode(){
        var b=new StringBuilder(header).Append("\r\n");
        foreach(var p in values)b.Append(p.Key).Append('=').Append(p.Value).Append("\r\n");
        if(b.Length>4096)throw new InvalidDataException();
        return b.ToString();
    }
    internal static ThemeDocument Parse(string text,HashSet<string> allowed=null,List<string> skipped=null){
        if(string.IsNullOrEmpty(text)||text.Length>4096)throw new InvalidDataException();
        if(text[0]=='\ufeff')text=text.Substring(1);
        if(text.Replace("\r\n","\n").Contains('\r')||text.Any(c=>c>126||c<32&&c!='\r'&&c!='\n'))throw new InvalidDataException();
        var seen=new HashSet<string>(StringComparer.Ordinal);
        var doc=new ThemeDocument();
        using(var reader=new StringReader(text)){
            string line;
            while((line=reader.ReadLine())!=null){
                if(line=="")continue;
                if(doc.header==null){
                    if(line!="[ShareY.Appearance.v1]"&&line!="[ShareX-Lite.Appearance.v1]"&&
                       line!="[ShareY.Appearance.v2]"&&line!="[ShareY.Appearance.v3]")throw new InvalidDataException();
                    doc.header=line;continue;
                }
                int i=line.IndexOf('=');
                if(i<=0||i>64||i==line.Length-1)throw new InvalidDataException();
                string name=line.Substring(0,i),value=line.Substring(i+1);
                if(name.Any(ch=>!char.IsLetterOrDigit(ch)&&ch!='_')||!seen.Add(name))throw new InvalidDataException();
                if(allowed!=null&&!allowed.Contains(name)){
                    skipped?.Add(name);continue;
                }
                doc.values.Add(name,value);
            }
        }
        if(doc.header==null||doc.values.Count==0)throw new InvalidDataException();
        return doc;
    }
    internal bool Linked=>Get("HasOtherPalette")==0||palette.All(k=>Get(k)==Get("Other"+k));
    internal void Pair(bool together){
        if(header.EndsWith("v1]"))header="[ShareY.Appearance.v2]";
        if(together||Get("HasOtherPalette")==0)
            foreach(string key in palette)this["Other"+key]=this[key];
        Set("HasOtherPalette",1);
    }
    internal void SwitchMode(int mode,bool day){
        if(Get("PaletteSide")!=(day?1:2)&&Get("HasOtherPalette")!=0){
            foreach(string key in palette){
                string value=this[key];this[key]=this["Other"+key];this["Other"+key]=value;
            }
        }
        Set("Mode",mode);Set("PaletteSide",day?1:2);
    }
    internal void ResetColors(){
        Set("Accent",Automatic);Set("Background",Automatic);Set("Foreground",Automatic);
    }
    // Tile selection has the same scope as a factory palette. Full
    // appearance documents are still transferred by explicit INI import.
    internal void UseColors(ThemeDocument other){
        var source=other.Copy();
        source.Pair(false);
        source.SwitchMode(Get("Mode"),Get("PaletteSide")==1);
        Pair(false);
        foreach(var name in palette){
            this[name]=source[name];this["Other"+name]=source["Other"+name];
        }
    }
    internal static string ReadFile(string path){
        if(!Path.GetExtension(path).Equals(".ini",StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
        LocalAsset.Check(path,false);
        using(var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read)){
            if(file.Length<=0||file.Length>4096)throw new InvalidDataException();
            using(var reader=new StreamReader(file,new UTF8Encoding(false,true),false))return reader.ReadToEnd();
        }
    }
 }
 internal static partial class LocalAsset {
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,EntryPoint="GetLongPathNameW")]
    private static extern int LongName(string path,StringBuilder name,int size);
    internal static string FullName(string path){
        var b=new StringBuilder(260);
        int n=LongName(path,b,b.Capacity);
        if(n<=0||n>=b.Capacity)throw new InvalidDataException();
        return b.ToString().TrimEnd('\\');
    }
    internal static bool ProfileLocation(string path,string installed){
        if(!Path.GetFileName(path).Equals("settings.ini",StringComparison.OrdinalIgnoreCase))return false;
        string dir=Path.GetDirectoryName(path);
        if(dir.Equals(installed,StringComparison.OrdinalIgnoreCase)||dir.Equals(Program.Profile,StringComparison.OrdinalIgnoreCase))return true;
        if(!Path.GetFileName(dir).Equals("Data",StringComparison.OrdinalIgnoreCase))return false;
        // Other applications also use Data\settings.ini. Recognise a portable
        // ShareY folder even before its first run has created the profile.
        string root=Path.GetDirectoryName(dir);
        return File.Exists(Path.Combine(root,"ShareY.Core.dll"))||File.Exists(Path.Combine(root,"ShareY Preview.exe"))||
            File.Exists(Path.Combine(root,"ShareY.exe"));
    }
    private static ApplicationException ProtectedIni(bool theme)=>new ApplicationException(theme?
        "Сохраните тему вне папки настроек ShareY.":"Выберите локальный INI-файл вне папки программы.");
    internal static bool CheckIniExport(string path,bool theme){
        string parent=Check(Path.GetDirectoryName(path),true);
        if(!Path.GetExtension(path).Equals(".ini",StringComparison.OrdinalIgnoreCase)||
           path.IndexOf(':',2)>=0||!string.Equals(Path.GetFullPath(path),path,StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
        bool existing=File.Exists(path);
        string full=existing?FullName(Check(path,false)):Path.Combine(FullName(parent),Path.GetFileName(path));
        string installed=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"ShareY");
        if(ProfileLocation(full,installed)||!theme&&full.StartsWith(installed+"\\",StringComparison.OrdinalIgnoreCase))
            throw ProtectedIni(theme);
        return existing;
    }
    // Common exports also use [Lite]. Only full preferences have local
    // fields. Native storePrefs writes at most 12,288 UTF-16 characters.
    private static bool ContainsProfile(Stream file){
        var head=new char[16384];
        int n;
        // Some editors save UTF-16 without the byte order marker.
        int first=file.ReadByte(),second=file.ReadByte();
        file.Position=0;
        var encoding=first==0?Encoding.BigEndianUnicode:second==0?Encoding.Unicode:Encoding.UTF8;
        using(var reader=new StreamReader(file,encoding,true,1024,true))n=reader.ReadBlock(head,0,head.Length);
        using(var reader=new StringReader(new string(head,0,n))){
            bool lite=false;
            string line;
            while((line=reader.ReadLine())!=null){
                line=line.Trim();
                if(line.StartsWith("[",StringComparison.Ordinal)){
                    lite=line.Equals("[Lite]",StringComparison.OrdinalIgnoreCase);continue;
                }
                if(!lite)continue;
                int split=line.IndexOf('=');
                if(split<1)continue;
                switch(line.Substring(0,split).TrimEnd().ToUpperInvariant()){
                    case "FOLDER":case "EXPIREDAYS":case "LANGUAGEID":case "LANGUAGE":case "INTERFACEFONT":
                    case "KEYREGION":case "KEYMONITOR":case "KEYWINDOW":case "KEYVIDEO":case "KEYGIF":case "KEYPICKER":
                    case "PROFILENAME1":case "PROFILENAME2":case "PROFILENAME3":
                    case "PRESET1":case "PRESET2":case "PRESET3":return true;
                }
            }
        }
        return false;
    }
    internal static void WriteText(string path,string body,bool overwrite,bool theme){
        bool existing=CheckIniExport(path,theme);
        if(existing&&!overwrite)throw new IOException();
        var tmp=Path.Combine(Path.GetDirectoryName(path),".sy-"+Path.GetRandomFileName());
        var stream=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None);
        try{
            using(stream){
                var bytes=new UTF8Encoding(false,true).GetBytes(body);
                stream.Write(bytes,0,bytes.Length);stream.Flush(true);
            }
            // Preparing an export may involve an asynchronous native call.
            // Inspect the actual target again immediately before replacing it.
            if(CheckIniExport(path,theme)!=existing)throw new IOException();
            if(!existing){File.Move(tmp,path);return;}
            using(var current=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete)){
                if(ContainsProfile(current))throw ProtectedIni(theme);
                File.Replace(tmp,path,null);
            }
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
 }
}
