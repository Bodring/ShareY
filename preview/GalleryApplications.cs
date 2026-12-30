using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace ShareYPreview {
 // Use only the export template present in the file name. Grouping never
 // enumerates open windows, reads a title or writes application metadata.
 internal static class GalleryApplications {
    private static bool Separator(char c)=>c==' '||c=='_'||c=='-'||c=='.';
    private static bool Digit(char c)=>c>='0'&&c<='9';
    private static int DateToken(string s,int p,int end){
        if(end-p<8||!Digit(s[p])||!Digit(s[p+1]))return 0;
        if(end-p>=10&&s[p+2]=='.'&&s[p+5]=='.'&&Digit(s[p+3])&&Digit(s[p+4])&&
            Digit(s[p+6])&&Digit(s[p+7])&&Digit(s[p+8])&&Digit(s[p+9]))return 10;
        if(!Digit(s[p+2])||!Digit(s[p+3]))return 0;
        if(end-p>=10&&s[p+4]=='-'&&s[p+7]=='-'&&Digit(s[p+5])&&Digit(s[p+6])&&Digit(s[p+8])&&Digit(s[p+9]))return 10;
        return ((s[p]=='1'&&s[p+1]=='9')||(s[p]=='2'&&s[p+1]=='0'))&&Digit(s[p+4])&&Digit(s[p+5])&&Digit(s[p+6])&&Digit(s[p+7])?8:0;
    }
    private static int TimeToken(string s,int p,int end){
        if(end-p<6||!Digit(s[p])||s[p]>'2'||!Digit(s[p+1]))return 0;
        if(s[p+2]=='-'){
            if(end-p<8||!Digit(s[p+3])||s[p+3]>'5'||!Digit(s[p+4])||s[p+5]!='-'||!Digit(s[p+6])||s[p+6]>'5'||!Digit(s[p+7]))return 0;
            return end-p>=12&&s[p+8]=='-'&&Digit(s[p+9])&&Digit(s[p+10])&&Digit(s[p+11])&&
                (end-p==12||Separator(s[p+12]))?12:8;
        }
        return Digit(s[p+2])&&s[p+2]<='5'&&Digit(s[p+3])&&Digit(s[p+4])&&s[p+4]<='5'&&Digit(s[p+5])?6:0;
    }
    private static bool Suffix(string s,int p,int end,bool standalone){
        int n=end-p;
        if(n<4||n>16||n==14||(n&1)!=0)return false;
        bool digit=false,upper=false,lower=false;
        for(;p<end;p++){
            if(Digit(s[p]))digit=true;
            else if(s[p]>='a'&&s[p]<='z')lower=true;
            else if(s[p]>='A'&&s[p]<='Z')upper=true;
            else return false;
        }
        return !standalone||digit&&(lower||upper)||lower&&upper;
    }
    private static bool Sequence(string s,int p,int end){
        int date=DateToken(s,p,end);
        if(date!=0){
            p+=date;
            if(p==end)return true;
            if(!Separator(s[p++]))return false;
        }
        int time=TimeToken(s,p,end);
        if(time==0)return Suffix(s,p,end,date==0);
        p+=time;
        return p==end||Separator(s[p])&&Suffix(s,p+1,end,false);
    }
    private const int PrefixSlots=128;
    internal static string Name(MediaFile f)=>Name(f,null);
    private static string Name(MediaFile f,string[] previous){
        if(f.Type!=null)return "";
        string s=f.Path;
        int start=s.LastIndexOf('\\')+1,end=s.LastIndexOf('.');
        if(end-start<6||end-start>160)return "";
        const string annotation=" — разметка";
        // A marked copy may itself be based on a numbered duplicate.
        for(int i=0;i<2;i++){
            if(end-start>4&&s[end-1]==')'){
                int p=end-2;
                while(p>start&&Digit(s[p]))p--;
                if(p>start&&p<end-2&&s[p]=='('&&s[p-1]==' ')end=p-1;
            }
            if(i>0||end-start<=annotation.Length||
               string.CompareOrdinal(s,end-annotation.Length,annotation,0,annotation.Length)!=0)break;
            end-=annotation.Length;
        }
        bool letter=false;
        for(int p=start;p<=start+80&&p+5<=end;p++){
            if(!letter)letter=char.IsLetter(s,p);
            if(!letter||!Separator(s[p])||!Sequence(s,p+1,end))continue;
            int length=p-start;
            // App names often share their initial and differ only by a
            // version suffix. Confirm every hit using the whole prefix.
            int slot=(s[start]*7+length*31+s[p-1]*13+s[start+length/2])%PrefixSlots;
            string value=previous?[slot];
            if(value==null||value.Length!=length||string.CompareOrdinal(s,start,value,0,length)!=0){
                value=s.Substring(start,length).Trim();
                if(previous!=null)previous[slot]=value;
            }
            return value.Equals("ShareY",StringComparison.OrdinalIgnoreCase)?"":value;
        }
        return "";
    }
    [DllImport("shlwapi.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
    private static extern int StrCmpLogicalW(string a,string b);
    internal static List<MediaFile> Reorder(List<MediaFile> source,List<GalleryLayout.Group> groups,
            GalleryFilter filter,GalleryProfile marks,GalleryTerm term){
        var bins=new Dictionary<string,List<MediaFile>>(StringComparer.OrdinalIgnoreCase);
        // Reuse frequent app names for this pass only. Collisions fall back
        // to a normal substring and cannot merge distinct application names.
        string[] previous=null;
        bool limited=filter.Constrained||filter.Bucket>=0;
        int count=0;
        for(int i=0;i<source.Count;i++){
            var f=source[filter.Oldest?source.Count-1-i:i];
            if(limited&&!filter.Match(f,marks,term))continue;
            if(++count==PrefixSlots)previous=new string[PrefixSlots];
            string key=Name(f,previous);
            if(!bins.TryGetValue(key,out var bin))bins.Add(key,bin=new List<MediaFile>());
            bin.Add(f);
        }
        var titles=new List<string>(bins.Keys);
        titles.Sort((a,b)=>a.Length==0?(b.Length==0?0:1):b.Length==0?-1:StrCmpLogicalW(a,b));
        var all=new List<MediaFile>(count);
        foreach(var key in titles){
            var bin=bins[key];
            var group=new GalleryLayout.Group{App=key,Date=bin[0].Modified.Date,Start=all.Count,Count=bin.Count};
            foreach(var f in bin){all.Add(f);if(f.Type==null)group.Shots++;}
            groups.Add(group);
        }
        return all;
    }
 }
}
