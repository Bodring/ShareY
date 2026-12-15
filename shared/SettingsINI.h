#pragma once
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "Preferences.h"
#include "Adjustments.h"
#include "Files.h"

// Numeric interchange only. No platform shortcuts, paths, secrets or startup
// settings. Never derive this list by serializing a native profile.
enum {
    SY_INI_BAR_RADIUS=NSET, SY_INI_CONTRAST, SY_INI_CLEAR, SY_INI_SECONDS,
    SY_INI_DELAY, SY_INI_PREVIEW, SY_INI_CORNER, SY_INI_WIDTH, SY_INI_DISMISS,
    SY_INI_FILE, SY_INI_COUNT=SY_INI_FILE+FP_COUNT,
    SY_INI_MISSING=-2, SY_INI_MAX=1048576, SY_INI_BUFFER=2048
};
static inline const wchar_t *syIniName(int key){
    static const wchar_t *const extra[]={
        L"ToolbarRadius",L"ToolbarIconsContrast",L"ClearClipboard",L"ClipboardSeconds",
        L"CaptureDelay",L"ShowPreview",L"PreviewCorner",L"PreviewWidth",L"PreviewSeconds"
    };
    if(key<0||key>=SY_INI_COUNT)return NULL;
    if(key>=SY_INI_FILE)return fileKeys[key-SY_INI_FILE];
    if(key>=NSET)return extra[key-NSET];
    switch(key){
        case CURSOR:case SHADOW:case QUICK:case DETECT:case MAGNIFIER:case FRAME_RATIO:
        case SAVE:case COPY:case FMT:case QUALITY:case THRESHOLD:case CAPTURE_SOUND:
        case EXPORT_SCALE:case EXPORT_FILTER:case SCALE_ALL:case ACTION_SOUND:
        case THEME:case MODE:case HISTORY_ON:case KEYS:case RADIUS:case COMPACT:
            return meta[key].key;
        default:return NULL;
    }
}
static inline int syIniValid(int key,int v){
    if(!syIniName(key))return 0;
    if(key<NSET)return syPreference(key,v)==v;
    if(key>=SY_INI_FILE)return (unsigned)v<fileLimits[key-SY_INI_FILE];
    switch(key){
        case SY_INI_BAR_RADIUS:return syPreference(RADIUS,v)==v;
        case SY_INI_CONTRAST:case SY_INI_CLEAR:case SY_INI_PREVIEW:return v==0||v==1;
        case SY_INI_SECONDS:
            for(int i=0;i<5;i++)if(v==syClipboardInterval(i))return 1;
            return 0;
        case SY_INI_DELAY:return syCaptureDelay(v)==v;
        case SY_INI_CORNER:return v>=0&&v<=3;
        case SY_INI_WIDTH:return v>=280&&v<=480&&v%20==0;
        case SY_INI_DISMISS:return v>=2&&v<=30;
        default:return 0;
    }
}
static inline int syIniEqual(const char *start,const char *end,const wchar_t *name){
    while(start<end&&*name){
        unsigned a=(unsigned char)*start++,b=(unsigned)*name++;
        if(a>='A'&&a<='Z')a+=32;
        if(b>='A'&&b<='Z')b+=32;
        if(a!=b)return 0;
    }
    return start==end&&!*name;
}
static inline int syIniSpace(char c){return c==' '||c=='\t';}

// Host decodes UTF-8/UTF-16 before passing a bounded UTF-8 view. Only commit
// the patch when the whole input and the resulting output choices are valid.
static inline int syIniParse(const char *bytes,size_t size,int save,int copy,int *out){
    if(!bytes||!out||!size||size>SY_INI_MAX||memchr(bytes,0,size))return 0;
    int fields[SY_INI_COUNT],active=0,found=0,section=0;
    for(int k=0;k<SY_INI_COUNT;k++)fields[k]=SY_INI_MISSING;
    const char *p=bytes,*end=bytes+size;
    if(size>=3&&!memcmp(p,"\xef\xbb\xbf",3))p+=3;
    while(p<end){
        const char *first=p;
        while(p<end&&*p!='\r'&&*p!='\n')p++;
        const char *last=p;
        if(p<end&&*p=='\r')p++;
        if(p<end&&*p=='\n')p++;
        while(first<last&&syIniSpace(*first))first++;
        while(first<last&&syIniSpace(last[-1]))last--;
        if(first==last||*first==';'||*first=='#')continue;
        if(*first=='['){
            if(last[-1]!=']')return 0;
            active=syIniEqual(first,last,L"[Lite]");
            if(active&&section++)return 0;
            continue;
        }
        if(!active)continue;
        const char *eq=memchr(first,'=',(size_t)(last-first));
        if(!eq||eq==first)return 0;
        const char *stop=eq;
        while(stop>first&&syIniSpace(stop[-1]))stop--;
        int key=0;
        for(;key<SY_INI_COUNT;key++){
            const wchar_t *name=syIniName(key);
            if(name&&syIniEqual(first,stop,name))break;
        }
        if(key==SY_INI_COUNT)continue; // Older full [Lite] profiles include local fields.
        if(fields[key]!=SY_INI_MISSING)return 0;
        const char *q=eq+1;
        while(q<last&&syIniSpace(*q))q++;
        int neg=q<last&&*q=='-';
        if(neg)q++;
        if(q==last||last-q>9)return 0;
        int value=0;
        for(;q<last;q++){
            if(*q<'0'||*q>'9')return 0;
            value=value*10+(*q-'0');
        }
        if(neg)value=-value;
        if(!syIniValid(key,value))return 0;
        fields[key]=value;found++;
    }
    if(fields[SAVE]!=SY_INI_MISSING)save=fields[SAVE];
    if(fields[COPY]!=SY_INI_MISSING)copy=fields[COPY];
    if(!found||(!save&&!copy))return 0;
    memcpy(out,fields,sizeof(fields));
    return found;
}

static inline int syIniEncode(const int *values,char *out,size_t capacity){
    if(!out||!values||capacity<9||(!values[SAVE]&&!values[COPY]))return 0;
    memcpy(out,"[Lite]\r\n",8);
    size_t n=8;
    for(int k=0;k<SY_INI_COUNT;k++){
        const wchar_t *name=syIniName(k);
        if(!name)continue;
        if(!syIniValid(k,values[k]))return 0;
        while(*name){
            if(n>=capacity||*name>127)return 0;
            out[n++]=(char)*name++;
        }
        if(n>=capacity)return 0;
        int bytes=snprintf(out+n,capacity-n,"=%d\r\n",values[k]);
        if(bytes<0||(size_t)bytes>=capacity-n)return 0;
        n+=(size_t)bytes;
    }
    return (int)n;
}
