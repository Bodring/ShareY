#pragma once
// Single-face sfnt files only. No system registration, path caching or font enumeration.
#include <windows.h>
#include <wincrypt.h>
#include <string.h>

static unsigned syFont16(const BYTE *p){
    return ((unsigned)p[0]<<8)|p[1];
}
static DWORD syFont32(const BYTE *p){
    return ((DWORD)syFont16(p)<<16)|syFont16(p+2);
}
static BOOL syFontDigest(const BYTE *bytes,DWORD length,WCHAR hex[65]){
    static const WCHAR digits[]=L"0123456789abcdef";
    HCRYPTPROV provider=0;
    HCRYPTHASH digest=0;
    BYTE raw[32];DWORD n=sizeof(raw);
    if(!CryptAcquireContextW(&provider,NULL,MS_ENH_RSA_AES_PROV_W,PROV_RSA_AES,CRYPT_VERIFYCONTEXT|CRYPT_SILENT))return FALSE;
    BOOL ok=CryptCreateHash(provider,CALG_SHA_256,0,0,&digest)&&
        CryptHashData(digest,bytes,length,0)&&CryptGetHashParam(digest,HP_HASHVAL,raw,&n,0)&&n==sizeof(raw);
    if(digest)CryptDestroyHash(digest);
    CryptReleaseContext(provider,0);
    if(!ok)return FALSE;
    for(unsigned i=0;i<n;i++){
        hex[i*2]=digits[raw[i]>>4];
        hex[i*2+1]=digits[raw[i]&15];
    }
    hex[64]=0;return TRUE;
}

typedef struct {
    const BYTE *head;
    int weight;
    BOOL italic;
    WCHAR names[4][LF_FACESIZE]; // Current language, en-US, other Windows, Unicode
} SyFontInfo;

static BOOL syFontNames(const BYTE *p,DWORD length,SyFontInfo *face){
    if(length<6||syFont16(p)>1)return FALSE;
    unsigned count=syFont16(p+2),base=syFont16(p+4),records=6+12*count;
    if(records>base||base>length)return FALSE;
    DWORD storage=length-base;
    if(syFont16(p)==1){
        if(records+2>base)return FALSE;
        unsigned tags=syFont16(p+records);
        if(records+2+4*tags>base)return FALSE;
        for(unsigned i=0;i<tags;i++){
            const BYTE *t=p+records+2+4*i;
            if(syFont16(t)+syFont16(t+2)>storage)return FALSE;
        }
    }
    LANGID local=GetUserDefaultUILanguage();
    BOOL found=FALSE;
    for(unsigned i=0;i<count;i++){
        const BYTE *r=p+6+12*i;
        unsigned bytes=syFont16(r+8),offset=syFont16(r+10);
        if(offset+bytes>storage)return FALSE;
        // ID 1 is the legacy family that CreateFontW accepts, even for
        // separate semibold etc. faces with a shared typographic ID 16.
        if(syFont16(r+6)!=1||!bytes||bytes%2||bytes/2>=LF_FACESIZE)continue;
        unsigned platform=syFont16(r),enc=syFont16(r+2),lang=syFont16(r+4);
        if(platform!=0&&(platform!=3||(enc!=0&&enc!=1&&enc!=10)))continue;
        unsigned slot=platform==0?3:lang==local?0:lang==0x409?1:2;
        if(face->names[slot][0])continue;
        WCHAR name[LF_FACESIZE]={0};
        for(unsigned j=0;j<bytes/2;j++){
            WCHAR ch=(WCHAR)syFont16(p+base+offset+2*j);
            if(ch<32||(ch>=127&&ch<=159)||(ch>=0x2028&&ch<=0x202e)||(ch>=0x2066&&ch<=0x2069))return FALSE;
            name[j]=ch;
        }
        if(name[0]==L'@'||name[0]==L' '||name[bytes/2-1]==L' '||
           !WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name,(int)bytes/2,NULL,0,NULL,NULL))continue;
        memcpy(face->names[slot],name,sizeof(name));found=TRUE;
    }
    return found;
}

static BOOL syFontParse(const BYTE *data,DWORD size,SyFontInfo *face){
    if(size<12)return FALSE;
    BOOL otto=!memcmp(data,"OTTO",4);
    if(!otto&&syFont32(data)!=0x00010000u&&memcmp(data,"true",4))return FALSE;
    unsigned tables=syFont16(data+4),dirEnd=12+tables*16;
    if(!tables||tables>512||dirEnd>size)return FALSE;
    const BYTE *names=NULL;
    face->weight=FW_NORMAL;
    DWORD namesSize=0;
    BOOL cmap=FALSE,glyphs=FALSE,locations=FALSE,cff=FALSE;
    for(unsigned i=0;i<tables;i++){
        const BYTE *r=data+12+16*i;
        DWORD off=syFont32(r+8),len=syFont32(r+12);
        if(off<dirEnd||off%4||off>size||len>size-off)return FALSE;
        for(unsigned j=0;j<i;j++){
            const BYTE *prev=data+12+16*j;
            DWORD a=syFont32(prev+8),n=syFont32(prev+12);
            if(!memcmp(prev,r,4)||(n&&len&&off<a+n&&a<off+len))return FALSE;
        }
        if(!memcmp(r,"head",4)){
            if(len<54||syFont32(data+off+12)!=0x5f0f3cf5u)return FALSE;
            face->head=data+off;
        }else if(!memcmp(r,"name",4)){names=data+off;namesSize=len;}
        else if(!memcmp(r,"OS/2",4)&&len>=6){
            unsigned weight=syFont16(data+off+4);
            if(weight>=1&&weight<=1000)face->weight=(int)weight;
        }else if(!memcmp(r,"cmap",4))cmap=len>=12;
        else if(!memcmp(r,"glyf",4))glyphs=len!=0;
        else if(!memcmp(r,"loca",4))locations=len>=4;
        else if(!memcmp(r,"CFF ",4)||!memcmp(r,"CFF2",4))cff=len>=4;
    }
    if(!names||!face->head||!cmap||!(otto?cff:(glyphs&&locations)))return FALSE;
    face->italic=!!(syFont16(face->head+44)&2);
    // Validate the complete OpenType checksum, including the directory and
    // head.checkSumAdjustment. A short final word is zero padded.
    DWORD sum=0,i=0;
    for(;i+4<=size;i+=4)sum+=syFont32(data+i);
    for(;i<size;i++)sum+=(DWORD)data[i]<<(24-8*(i%4));
    return sum==0xb1b0afbau&&syFontNames(names,namesSize,face);
}

static BOOL syFontSelected(const WCHAR *family,const SyFontInfo *face){
    HDC dc=CreateCompatibleDC(NULL);
    if(!dc)return FALSE;
    HFONT font=CreateFontW(-14,0,0,0,face->weight,face->italic,0,0,DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,family);
    BOOL ok=FALSE;
    if(font){
        HGDIOBJ previous=SelectObject(dc,font);
        if(previous&&previous!=HGDI_ERROR){
            WCHAR actual[LF_FACESIZE]={0};
            BYTE selected[54];
            // GetFontData expects the sfnt tag in little-endian order.
            // Avoid silently picking another file with the same family name.
            ok=GetTextFaceW(dc,LF_FACESIZE,actual)>0&&
               CompareStringOrdinal(family,-1,actual,-1,TRUE)==CSTR_EQUAL&&
               GetFontData(dc,0x64616568u,0,selected,sizeof(selected))==sizeof(selected)&&
               !memcmp(selected,face->head,sizeof(selected));
            SelectObject(dc,previous);
        }
        DeleteObject(font);
    }
    DeleteDC(dc);return ok;
}

// Caller owns the returned handle and must call RemoveFontMemResourceEx.
static HANDLE shareyOpenFontFileEx(LPCWSTR absolutePath,WCHAR family[LF_FACESIZE],WCHAR hash[65],int *weight,BOOL *italic){
    if(weight)*weight=FW_NORMAL;
    if(italic)*italic=FALSE;
    if(family)family[0]=0;
    if(hash)hash[0]=0;
    if(!family||!hash||!absolutePath||!*absolutePath)return NULL;
    if(!(absolutePath[1]==L':'&&(absolutePath[2]==L'\\'||absolutePath[2]==L'/'))&&
       !(absolutePath[0]==L'\\'&&absolutePath[1]==L'\\'&&absolutePath[2]!=L'.'))return NULL;
    HANDLE file=CreateFileW(absolutePath,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                            FILE_FLAG_SEQUENTIAL_SCAN|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(file==INVALID_HANDLE_VALUE)return NULL;
    BY_HANDLE_FILE_INFORMATION info;
    DWORD got=0,size=0;
    BYTE *data=NULL;
    if(GetFileType(file)==FILE_TYPE_DISK&&GetFileInformationByHandle(file,&info)&&
       !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
       !info.nFileSizeHigh&&info.nFileSizeLow>=12&&info.nFileSizeLow<=16u*1024*1024){
        size=info.nFileSizeLow;
        data=(BYTE*)HeapAlloc(GetProcessHeap(),0,size);
        if(data&&(!ReadFile(file,data,size,&got,NULL)||got!=size))got=0;
    }
    CloseHandle(file);
    if(!data)return NULL;
    SyFontInfo face;ZeroMemory(&face,sizeof(face));
    HANDLE result=NULL;
    if(got==size&&syFontParse(data,size,&face)&&syFontDigest(data,size,hash)){
        DWORD count=0;
        HANDLE loaded=AddFontMemResourceEx(data,size,NULL,&count);
        if(loaded){
            for(unsigned i=0;count&&i<4;i++){
                if(face.names[i][0]&&syFontSelected(face.names[i],&face)){
                    memcpy(family,face.names[i],sizeof(face.names[i]));
                    if(weight)*weight=face.weight;
                    if(italic)*italic=face.italic;
                    result=loaded;break;
                }
            }
            if(!result)RemoveFontMemResourceEx(loaded);
        }
    }
    if(!result)hash[0]=0;
    HeapFree(GetProcessHeap(),0,data);return result;
}
static inline HANDLE shareyOpenFontFile(LPCWSTR absolutePath,WCHAR family[LF_FACESIZE],WCHAR hash[65]){
    return shareyOpenFontFileEx(absolutePath,family,hash,NULL,NULL);
}
