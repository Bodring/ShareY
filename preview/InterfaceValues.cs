using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;

namespace ShareYPreview {
 // InterfaceSpec.txt is also compiled into the standalone HTML calibrator.
 // Keep the wire format independent of the chosen display language and DPI.
 internal sealed class InterfaceValues {
    internal const string Header="ShareY M1 · UI 1",Prefix="Параметры: ";
    internal sealed class Field {
        internal string Group,Key,Title,Unit,WeightKey;
        internal double Default,Minimum,Maximum,Step,Thin,Compact;
        internal int Weight;
        internal bool Type=>Weight!=0;
        internal double At(double value)=>Math.Round(Math.Min(Maximum,Math.Max(Minimum,
            Minimum+Step*Math.Round((value-Minimum)/Step,MidpointRounding.AwayFromZero))),3);
    }
    private static readonly CultureInfo Invariant=CultureInfo.InvariantCulture;
    private static readonly Dictionary<string,Field> Table=new Dictionary<string,Field>(StringComparer.Ordinal);
    internal static readonly Field[] Fields;
    internal static readonly InterfaceValues Default;
    internal static readonly string[] Groups;
    static InterfaceValues(){
        var items=new List<Field>();
        string group=null;
        using(var file=typeof(InterfaceValues).Assembly.GetManifestResourceStream("ShareY.Interface"))
        using(var reader=new StreamReader(file,Encoding.UTF8)){
            for(string row;(row=reader.ReadLine())!=null;){
                if(row.Length==0)continue;
                if(row[0]=='['){group=row.Substring(1,row.Length-2);continue;}
                var p=row.Split('|');
                double Number(int i)=>double.Parse(p[i].Length==0?p[2]:p[i],Invariant);
                var field=new Field{Group=group,Key=p[0],Title=p[1],Default=Number(2),Minimum=Number(3),
                    Maximum=Number(4),Step=Number(5),Unit=p[6],Weight=p[7]==""?0:int.Parse(p[7],Invariant),
                    Thin=Number(8),Compact=Number(9)};
                // Layout and painting ask for the same eight role keys on every frame.
                if(field.Type)field.WeightKey=field.Key+"Weight";
                items.Add(field);Table.Add(field.Key,field);
            }
        }
        Fields=items.ToArray();Groups=Fields.Select(x=>x.Group).Distinct().ToArray();
        using(var file=typeof(InterfaceValues).Assembly.GetManifestResourceStream("ShareY.InterfaceDefault"))
        using(var reader=new StreamReader(file,Encoding.UTF8))Default=Parse(reader.ReadToEnd());
    }
    // A sparse map keeps an untouched profile on the original drawing path.
    private readonly Dictionary<string,double> changes=new Dictionary<string,double>(StringComparer.Ordinal);
    internal bool Original=>changes.Count==0;
    internal double this[string key]=>changes.TryGetValue(key,out double n)?n:Table[key].Default;
    internal int Int(string key)=>(int)Math.Round(this[key]);
    internal double Factor(string key)=>changes.TryGetValue(key,out double n)?n/Table[key].Default:1;
    internal double Effective(Field f){
        double n=this[f.Key];
        if(f.Type)n*=Factor("text");
        switch(f.Key){
            case "row":case "step":case "cap":case "input":case "space":case "group":case "menuRow":case "menuTwo":
            case "pad":case "inset":case "menuPad":case "lineSpace":n*=Factor("density");break;
            case "corner":n*=Factor("radius");break;
        }
        return Math.Round(n,2,MidpointRounding.AwayFromZero);
    }
    internal bool Weight(string key,bool fallback)=>Table.TryGetValue(key,out var f)&&f.Type&&
        changes.TryGetValue(f.WeightKey,out double x)?x==600:fallback;
    internal void Set(string key,double n){
        if(double.IsNaN(n)||double.IsInfinity(n))throw new FormatException();
        double baseline;
        if(Table.TryGetValue(key,out var f)){
            if(n<f.Minimum||n>f.Maximum)throw new FormatException();
            baseline=f.Default;n=f.At(n);
        }else{
            if(!key.EndsWith("Weight",StringComparison.Ordinal)||!Table.TryGetValue(key.Substring(0,key.Length-6),out f)||
                !f.Type||(n!=400&&n!=600))throw new FormatException();
            baseline=f.Weight;
        }
        if(n==baseline)changes.Remove(key);else changes[key]=n;
    }
    internal InterfaceValues Copy(){
        var result=new InterfaceValues();
        foreach(var pair in changes)result.changes.Add(pair.Key,pair.Value);
        return result;
    }
    internal bool Same(InterfaceValues other)=>other!=null&&changes.Count==other.changes.Count&&
        changes.All(p=>other.changes.TryGetValue(p.Key,out double val)&&val==p.Value);
    internal static InterfaceValues Preset(int index){
        var result=new InterfaceValues();
        if(index!=0)foreach(var f in Fields)result.Set(f.Key,index==1?f.Thin:f.Compact);
        return result;
    }
    internal string Export(){
        var values=changes.OrderBy(p=>p.Key,StringComparer.Ordinal).Select(p=>p.Key+"="+p.Value.ToString("0.###",Invariant));
        return Header+"\r\n"+Prefix+(Original?"default":string.Join(" ",values));
    }
    internal static InterfaceValues Parse(string text){
        if(string.IsNullOrEmpty(text)||text.Length>8192)throw new FormatException();
        using(var reader=new StringReader(text)){
            if(reader.ReadLine()!=Header)throw new FormatException();
            string line=reader.ReadLine();
            if(line==null||!line.StartsWith(Prefix,StringComparison.Ordinal))throw new FormatException();
            var result=new InterfaceValues();
            string data=line.Substring(Prefix.Length).Trim();
            if(data=="default")return result;
            if(data.Length==0)throw new FormatException();
            var seen=new HashSet<string>(StringComparer.Ordinal);
            foreach(string token in data.Split(new[]{' ','\t'},StringSplitOptions.RemoveEmptyEntries)){
                string[] pair=token.Split('=');
                if(pair.Length!=2||!seen.Add(pair[0])||!double.TryParse(pair[1],NumberStyles.AllowLeadingSign|
                    NumberStyles.AllowDecimalPoint,Invariant,out double n))throw new FormatException();
                result.Set(pair[0],n);
            }
            return result;
        }
    }
    internal double TextSize(string role,double reference)=>reference*Factor("text")*Factor(role);
    internal int PhysicalFont(string role,int reference,double zoom)=>
        Math.Max(8,(int)Math.Round(TextSize(role,reference)*zoom));
    // A surface, a control, its inset state and the window each use a single
    // curve. Legacy call sites supply their original role through nominal.
    internal double Corner(int nominal){
        if(Original)return nominal;
        if(nominal>=15)return 1.5*this["radius"];
        if(nominal>=10)return this["radius"];
        if(nominal>=8)return this["corner"]*Factor("radius");
        return Math.Max(0,Segments-GroupInset);
    }
    internal int ControlHeight=>Int("input");
    // Keep half-unit settings until the final scale is known. Concentric
    // curves share the same rounded outer edge and the actual pixel inset.
    internal const int GroupInset=4;
    internal double Segments=>Math.Min(15,this["radius"]*Factor("corner"));
    internal int ControlRadius(double scale)=>(int)Math.Round(Corner(9)*scale);
    // A missing override preserves each existing button's own default.
    internal int ButtonRadius(int width,int height,int fallback){
        int amount=Int("buttonRound");
        return amount<0?fallback:(Math.Max(0,Math.Min(width,height))*amount+100)/200;
    }
    internal int ButtonPercent=>Int("buttonRound")<0?
        Math.Min(100,(int)Math.Round(40*Corner(9)/ControlHeight)*5):Int("buttonRound");
    internal int GroupRadius(double scale)=>(int)Math.Round(Segments*scale);
    internal static int InsetRadius(int outer,int inset)=>Math.Max(0,outer-inset);
    internal int ItemRadius(double scale)=>InsetRadius(GroupRadius(scale),(int)Math.Round(GroupInset*scale));
    internal int Gap=>Math.Max(4,Int("space"));
    internal int Padding=>Int("inset");
    internal int IconGap=>Int("iconGap");
    internal double Density=>Factor("density");
    internal int IconPixels(double zoom)=>(int)Math.Round(Int("icon")*zoom);
    internal int Height(double densityScale,int offset=0)=>(int)Math.Round((ControlHeight+offset)*densityScale);
    internal static InterfaceValues FromProfile(string directory){
        try{
            var file=new FileInfo(Path.Combine(directory,"interface-m1.txt"));
            if(file.Exists&&file.Length<=8192&&(file.Attributes&FileAttributes.ReparsePoint)==0)
                return Parse(File.ReadAllText(file.FullName,Encoding.UTF8));
        }catch(Exception ex)when(ex is FormatException||ex is IOException||ex is UnauthorizedAccessException){
#if !PREVIEW_ENGINE
            Program.Log(ex);
#endif
        }
        return Default;
    }
#if !PREVIEW_ENGINE
    private static string ConfigFile=>Path.Combine(Program.Profile,"interface-m1.txt");
    internal void Save()=>GalleryProfile.Atomic(ConfigFile,Export(),Encoding.UTF8);
    internal static InterfaceValues Read()=>FromProfile(Program.Profile);
#endif
 }
}
