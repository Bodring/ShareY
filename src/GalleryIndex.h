#pragma once
// The native history and the Preview gallery share gallery-v1.txt. Read
// bytes explicitly: CRT text mode accepts some invalid UTF-8 and treats
// a literal 0x1A as EOF, hiding every mark after that byte.
#define AL_INDEX_BYTES (64u*1024*1024)
static LONG alIndexSeen;
static void alRememberIndex(void){
    WCHAR path[MAX_PATH];
    if(SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s\\gallery-v1.txt",dataDir))&&
       GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES)InterlockedExchange(&alIndexSeen,1);
}
// Expiry and its dry run own this read-only table until HeapDestroy.
// Bulk reads use more buckets and allocate zeroed marks in 64 KiB pages.
typedef struct AlReadMarks {
    UINT count;
    SIZE_T available;
    BYTE *next;
    AlMark *slots[];
} AlReadMarks;
static BOOL alReadStorage(AlWorker *w,DWORD bytes){
    if(bytes<65536)return TRUE;
    UINT n=min(524287u,bytes/48u)|1u;
    w->readMarks=alAlloc(w,sizeof(AlReadMarks)+(SIZE_T)n*sizeof(AlMark*));
    if(!w->readMarks)return FALSE;
    w->readMarks->count=n;return TRUE;
}
static AlMark *alMark(AlWorker *w,LPCWSTR path,BOOL create){
    // Do not depend on the process CRT locale. The corresponding .NET
    // dictionary uses StringComparer.OrdinalIgnoreCase.
    WCHAR key[3*MAX_PATH];
    int n=LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_UPPERCASE,path,-1,key,ARRAYSIZE(key),NULL,NULL,0);
    if(!n){w->prefs.damaged=TRUE;return NULL;}
    unsigned hash=0;
    for(int i=0;i<n-1;i++)hash=hash*31+key[i];
    AlReadMarks *read=w->readMarks;
    AlMark **slot=read?&read->slots[hash%read->count]:&w->prefs.marks[hash%ARRAYSIZE(w->prefs.marks)];
    for(AlMark *p=*slot;p;p=p->next){
        int same=CompareStringOrdinal(p->path,-1,path,-1,TRUE);
        if(!same){w->prefs.damaged=TRUE;return NULL;}
        if(same==CSTR_EQUAL)return p;
    }
    if(!create)return NULL;
    SIZE_T bytes=sizeof(AlMark)+sizeof(WCHAR)*wcslen(path);
    AlMark *p;
    if(read){
        bytes=(bytes+sizeof(void*)-1)&~(sizeof(void*)-1);
        if(bytes>65536)return NULL;
        if(bytes>read->available){
            read->next=alAlloc(w,65536);if(!read->next)return NULL;
            read->available=65536;
        }
        p=(AlMark*)read->next;read->next+=bytes;read->available-=bytes;
    }else{
        p=alAlloc(w,bytes);if(!p)return NULL;
    }
    wcscpy(p->path,path);p->next=*slot;*slot=p;return p;
}
static BOOL alIndexValue(LPCWSTR text){
    return *text&&!wcspbrk(text,L"\t\r\n\x1a")&&
        WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text,-1,NULL,0,NULL,NULL)>0;
}
// A path written by the gallery is absolute and normalized. Keep unusual
// imported rows intact, but never infer permission to delete from them.
// Do not probe archive paths here: they may be offline or untrusted.
static BOOL alIndexPath(LPCWSTR path){
    if(!((*path>='a'&&*path<='z')||(*path>='A'&&*path<='Z'))||path[1]!=':'||path[2]!='\\')return FALSE;
    for(LPCWSTR p=path+3;;p++){
        if(!*p||*p=='\\'){
            if(p[-1]=='\\'||p[-1]=='.'||p[-1]==' ')return FALSE;
            if(!*p)return TRUE;
        }else if(*p<32||*p=='/'||*p==':'||*p=='*'||*p=='?'||*p=='"'||*p=='<'||*p=='>'||*p=='|')return FALSE;
    }
}
static BOOL alIndexRow(AlWorker *w,const BYTE *bytes,int len,BOOL header){
    BOOL cr=len&&bytes[len-1]=='\r';
    if(cr)len--;
    if(header&&len>=3&&!memcmp(bytes,"\xef\xbb\xbf",3)){bytes+=3;len-=3;}
    WCHAR row[MAX_PATH+33];
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(LPCSTR)bytes,len,row,ARRAYSIZE(row)-1);
    if(n<4||n+cr>MAX_PATH+32)return FALSE;
    row[n]=0;
    if(header)return !wcscmp(row,L"ShareY.Gallery.1");
    DWORD value=0;
    int i=1;
    for(;i<n&&row[i]!='\t';i++){
        unsigned digit=(unsigned)row[i]-'0';
        if(digit>9||value>(0x7fffffffu-digit)/10)return FALSE;
        value=value*10+digit;
    }
    if(i<2||i>=n-1||n-i-1>=MAX_PATH)return FALSE;
    LPCWSTR text=row+i+1;
    if(wcspbrk(text,L"\t\r"))return FALSE;
    if(row[0]=='D'&&value>0&&value<AL_ROOTS){
        if(w->prefs.folders[value][0])return FALSE;
        wcscpy(w->prefs.folders[value],text);return TRUE;
    }
    if(row[0]=='A'&&value<AL_BOOKS&&n-i-1<AL_NAME_LEN){
        if(w->prefs.names[value][0])return FALSE;
        wcscpy(w->prefs.names[value],text);return TRUE;
    }
    if(row[0]!='P'||!value)return FALSE;
    if((value&1)&&!alIndexPath(text))w->prefs.ambiguous=TRUE;
    AlMark *mark=alMark(w,text,TRUE);
    if(!mark||mark->mask)return FALSE;
    mark->mask=value;return TRUE;
}
static BOOL alIndexRows(AlWorker *w,HANDLE file,DWORD expected){
    BYTE block[16384],row[3*(MAX_PATH+33)];
    DWORD bytes,total=0;
    int used=0;BOOL header=TRUE;
    for(;;){
        if(!ReadFile(file,block,sizeof(block),&bytes,NULL)||bytes>expected-total)return FALSE;
        if(!bytes)return !header&&!used&&total==expected;
        total+=bytes;
        for(DWORD i=0;i<bytes;i++){
            BYTE c=block[i];
            if(c=='\n'){
                if(!alIndexRow(w,row,used,header))return FALSE;
                header=FALSE;used=0;
            }else{
                if(!c||c==0x1a||used>=(int)sizeof(row))return FALSE;
                row[used++]=c;
            }
        }
    }
}
// Collect the identity from the very handle whose contents we parse.
static BOOL alOpenIndex(LPCWSTR path,HANDLE *file,AlIndexStamp *stamp){
    ZeroMemory(stamp,sizeof(*stamp));
    *file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,NULL);
    if(*file==INVALID_HANDLE_VALUE){
        DWORD error=GetLastError();
        return (error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND)&&
            !InterlockedCompareExchange(&alIndexSeen,0,0);
    }
    InterlockedExchange(&alIndexSeen,1);
    BY_HANDLE_FILE_INFORMATION info;
    FILE_BASIC_INFO basic;
    if(!GetFileInformationByHandle(*file,&info)||info.nFileSizeHigh||info.nFileSizeLow>AL_INDEX_BYTES||
       (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_DEVICE))||
       !GetFileInformationByHandleEx(*file,FileBasicInfo,&basic,sizeof(basic))){
        CloseHandle(*file);*file=INVALID_HANDLE_VALUE;return FALSE;
    }
    stamp->present=TRUE;stamp->volume=info.dwVolumeSerialNumber;
    stamp->high=info.nFileIndexHigh;stamp->low=info.nFileIndexLow;stamp->bytes=info.nFileSizeLow;
    stamp->created=basic.CreationTime;stamp->written=basic.LastWriteTime;stamp->changed=basic.ChangeTime;
    return TRUE;
}
static BOOL alReadIndex(AlWorker *w,LPCWSTR path){
    HANDLE file;
    if(!alOpenIndex(path,&file,&w->prefs.stamp))return FALSE;
    if(file==INVALID_HANDLE_VALUE)return TRUE;
    BOOL ok=alIndexRows(w,file,w->prefs.stamp.bytes);
    CloseHandle(file);return ok;
}
static BOOL alCurrentIndex(LPCWSTR path,const AlIndexStamp *saved){
    HANDLE file;AlIndexStamp current;
    if(!alOpenIndex(path,&file,&current))return FALSE;
    if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
    return !memcmp(saved,&current,sizeof(current));
}
#include "RetentionBinding.h"
static BOOL alPublishIndex(AlPrefs *p,LPCWSTR tmp,LPCWSTR path){
    WIN32_FILE_ATTRIBUTE_DATA temp;
    if(!GetFileAttributesExW(tmp,GetFileExInfoStandard,&temp)||temp.nFileSizeHigh||temp.nFileSizeLow>AL_INDEX_BYTES)return FALSE;
    // A normal edit can advance an existing, matching binding only. Missing
    // or mismatched metadata never becomes trusted through a gallery edit.
    AlBinding saved,prior,next,pending;
    int state=p->stamp.present&&alHasRetentionRows()?alReadBinding(&saved):0;
    if(state==-2||(state==1&&!alHashIndex(path,&p->stamp,&prior)))return FALSE;
    BOOL advance=state==1&&!memcmp(&prior,&saved,sizeof(saved));
    if(advance){
        if(!alHashIndex(tmp,NULL,&next))return FALSE;
        advance=memcmp(&saved,&next,sizeof(saved))!=0;
    }
    if(advance){
        pending=saved;memcpy(pending.tag,alPendingTag,sizeof(pending.tag));
        if(!alWriteBinding(&saved,&pending))return FALSE;
    }
    DWORD flags=MOVEFILE_WRITE_THROUGH|(p->stamp.present?MOVEFILE_REPLACE_EXISTING:0);
    if(!alCurrentIndex(path,&p->stamp)||!MoveFileExW(tmp,path,flags)){
        if(advance&&alCurrentIndex(path,&p->stamp))alWriteBinding(&pending,&saved);
        return FALSE;
    }
    if(advance)alWriteBinding(&pending,&next); // interrupted publication leaves an explicit pause
    InterlockedExchange(&alIndexSeen,1);
    HANDLE file;
    if(!alOpenIndex(path,&file,&p->stamp))p->damaged=TRUE;
    if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
    return TRUE;
}
