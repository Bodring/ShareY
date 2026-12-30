using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;

[assembly: System.Reflection.AssemblyMetadata("ShareYLayout", "2")]

namespace ShareYPreview {
 internal sealed class OptionalTool {
    internal readonly string Id,Hash,Icon;
    private readonly string[] captions;
    internal string Caption(int language){return captions[Math.Min(5,Math.Max(0,language))];}
    internal static readonly string[] Locales={"ru","en","de","es","fr","zh-CN"};
    internal OptionalTool(string id,Dictionary<string,string> values){
        ValidateId(id);
        Id=id;
        if(values.Keys.Any(k=>k!="sha256"&&k!="version"&&k!="icon"&&!Locales.Contains(k)))throw new InvalidDataException();
        string hash,version,icon,local;Version parsed;
        if(!values.TryGetValue("sha256",out hash)||hash.Length!=64||!hash.All(Uri.IsHexDigit)||
           !values.TryGetValue("version",out version)||!Version.TryParse(version,out parsed)||parsed.ToString()!=version)throw new InvalidDataException();
        Hash=hash;
        Icon=values.TryGetValue("icon",out icon)?icon:"window";
        if(!new[]{"window","tool-text","tool-image","tool-magnify","format","shortcuts","settings","info","recent","eyedropper"}.Contains(Icon))
            throw new InvalidDataException();
        captions=new string[6];
        if(!values.ContainsKey("en"))throw new InvalidDataException();
        for(int i=0;i<6;i++){
            string caption=values.TryGetValue(Locales[i],out local)?local:values["en"];
            if(caption.Length<1||caption.Length>48||caption.Any(ch=>char.IsControl(ch)||char.GetUnicodeCategory(ch)==System.Globalization.UnicodeCategory.Format))
                throw new InvalidDataException();
            captions[i]=caption;
        }
    }
    internal static void ValidateId(string id){
        if(id.Length<2||id.Length>40||id[0]<'a'||id[0]>'z'||id.Last()=='-'||
           id.Any(ch=>!(ch>='a'&&ch<='z'||ch>='0'&&ch<='9'||ch=='-')))throw new InvalidDataException();
        if(id=="con"||id=="nul"||id=="prn"||id=="aux"||
           (id.Length==4&&(id.StartsWith("com",StringComparison.Ordinal)||id.StartsWith("lpt",StringComparison.Ordinal))&&
            id[3]>='0'&&id[3]<='9'))throw new InvalidDataException();
    }
 }
 // This data contract is shared with the standalone layout editor.
 // No paths, commands to execute, free-form labels or event handlers.
 internal sealed class LayoutSpec {
    internal static readonly string[] DefaultQuick={"annotate","ocr","qr","repeat"};
    internal static readonly string[] DefaultNav={"label","record","gallery","picker"};
    internal static readonly string[] DefaultSections={"settings","region","after","binds","format","files","look","colors","about"};
    private static readonly string[] legacySections={"profiles","video","browser","help"};
    internal string[] Quick=DefaultQuick,Navigation=DefaultNav,Sections=DefaultSections;
    internal int Frame=1;
    internal bool Dense;
    internal static string Key(string entry){return entry.StartsWith("-",StringComparison.Ordinal)?entry.Substring(1):entry;}
    internal static IEnumerable<string> MergeHelp(string[] sections){
        bool merged=false,visible=sections.Contains("help")||sections.Contains("about");
        foreach(string s in sections){
            string id=Key(s);
            if(id=="browser"||id=="profiles"||id=="video")continue;
            if(id=="help"||id=="about"){
                if(!merged&&(!visible||!s.StartsWith("-",StringComparison.Ordinal))){
                    yield return visible?"about":"-about";
                    merged=true;
                }
            }else yield return s;
        }
    }
    private static void Check(bool valid){if(!valid)throw new InvalidDataException("Invalid ShareY layout");}
    internal static Dictionary<string,Dictionary<string,string>> ReadDocument(string filename,bool tools){
        var rows=new Dictionary<string,Dictionary<string,string>>(StringComparer.Ordinal);
        Dictionary<string,string> part=null;
        using(var file=new FileStream(filename,FileMode.Open,FileAccess.Read,FileShare.Read)){
            if(file.Length<1||file.Length>65536)throw new InvalidDataException();
            using(var input=new StreamReader(file,new UTF8Encoding(false,true),false)){
                string s;
                while((s=input.ReadLine())!=null){
                    s=s.Trim();
                    if(s.Length==0||s[0]=='#')continue;
                    if(s.Length>512)throw new InvalidDataException();
                    if(s[0]=='['&&s.EndsWith("]")){
                        string id=s.Substring(1,s.Length-2);
                        if(rows.Count>=65||id!="layout"&&(!tools||!id.StartsWith("tool.",StringComparison.Ordinal)))throw new InvalidDataException();
                        part=new Dictionary<string,string>(StringComparer.Ordinal);
                        rows.Add(id,part);
                    }else{
                        int k=s.IndexOf('=');
                        if(k<1||part==null||part.Count>=10)throw new InvalidDataException();
                        part.Add(s.Substring(0,k).Trim(),s.Substring(k+1).Trim());
                    }
                }
            }
        }
        if(!rows.ContainsKey("layout"))throw new InvalidDataException();
        return rows;
    }
    internal static LayoutSpec Parse(IDictionary<string,string> fields,IEnumerable<string> commands,IEnumerable<string> modules){
        var config=new LayoutSpec();
        string version;
        Check(fields.TryGetValue("api",out version)&&(version=="1"||version=="2"));
        Check(fields.Keys.All(k=>k=="api"||k=="quick"||k=="sidebar"||
            version=="2"&&(k=="sections"||k=="density"||k=="frame")));
        string raw;
        if(fields.TryGetValue("quick",out raw)){
            string[] quick=raw.Split(',');
            Check(quick.Length==4&&quick.Distinct().Count()==4&&quick.All(id=>commands.Contains(id)||modules.Contains(id)));
            config.Quick=quick;
        }
        if(fields.TryGetValue("sidebar",out raw)){
            string[] nav=raw.Split(',');
            Check(nav.Length>=4&&nav.Length<=6&&nav.Distinct().Count()==nav.Length&&
                !DefaultNav.Except(nav).Any()&&nav.All(id=>DefaultNav.Contains(id)||modules.Contains(id)));
            config.Navigation=nav;
        }
        if(fields.TryGetValue("sections",out raw)){
            string[] sections=raw.Split(',');
            var ids=sections.Select(Key).ToArray();
            // Retain old layout files without reintroducing child pages into the sidebar.
            Check(ids.Length>0&&ids.Length<=DefaultSections.Length+legacySections.Length&&ids.Distinct().Count()==ids.Length&&
                !sections.Contains("-settings")&&ids.All(id=>legacySections.Contains(id)||DefaultSections.Contains(id)));
            config.Sections=MergeHelp(sections).Concat(DefaultSections.Except(ids.Select(id=>id=="help"?"about":id))).ToArray();
        }
        if(fields.TryGetValue("density",out raw)){
            Check(raw=="normal"||raw=="compact");config.Dense=raw=="compact";
        }
        if(fields.TryGetValue("frame",out raw)){
            Check(raw=="M1"||raw=="M2"||raw=="M3a");config.Frame=raw=="M1"?1:raw=="M2"?2:3;
        }
        return config;
    }
 }
}
