#pragma once
#include <windows.h>
#include <string.h>
#include <limits.h>

// Reuse one UTF-16 path buffer per walk. Do not marshal WIN32_FIND_DATA
// (including both its short and long names) as new strings for every file.
// The caller owns FindClose, including on cancellation or an exception.
typedef struct { ULONGLONG size,created,written; int kind; } PVEntry;
static ULONGLONG pvStamp(FILETIME t) {return ((ULONGLONG)t.dwHighDateTime<<32)|t.dwLowDateTime;}
static WCHAR pvLower(WCHAR c) {return c>=L'A' && c<=L'Z' ? c+32 : c;}
static int pvKind(const WCHAR *name,unsigned n) {
    if (n<5) return 0;
    WCHAR a=pvLower(name[n-3]), b=pvLower(name[n-2]), c=pvLower(name[n-1]);
    if (name[n-4]=='.') {
        if ((a=='g' && b=='i' && c=='f') || (a=='m' && b=='p' && c=='4')) return 2;
        if ((a=='p' && b=='n' && c=='g') || (a=='j' && b=='p' && c=='g')) return 1;
    } else if (name[n-5]=='.' && pvLower(name[n-4])=='j' && a=='p' && b=='e' && c=='g') return 1;
    return 0;
}
// Positive = full path length, 0 = end, -1 = unreadable, -2 = skip.
__declspec(dllexport) int WINAPI PV_CatalogNext(HANDLE *search,WCHAR *path,unsigned capacity,
                                                unsigned prefix,PVEntry *entry) {
    if (!search || !path || !entry || capacity!=MAX_PATH || !prefix || prefix>=capacity-1 ||
        path[prefix-1]!=L'\\') return -1;
    WIN32_FIND_DATAW f;
    if (*search==INVALID_HANDLE_VALUE) {
        path[prefix]=L'*';path[prefix+1]=0;
        *search=FindFirstFileExW(path,FindExInfoBasic,&f,FindExSearchNameMatch,NULL,0);
        if (*search==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_NOT_FOUND ? 0 : -1;
    } else if (!FindNextFileW(*search,&f)) return GetLastError()==ERROR_NO_MORE_FILES ? 0 : -1;
    if (f.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_HIDDEN|
                              FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_OFFLINE)) return -2;
    unsigned n=0;
    while (n<capacity-prefix && f.cFileName[n]) ++n;
    if (!n || n>=capacity-prefix) return -2;
    if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        if (f.cFileName[0]=='.' || prefix+n>245) return -2;
        entry->kind=3;
    } else {
        if (!(f.nFileSizeLow|f.nFileSizeHigh) || !(entry->kind=pvKind(f.cFileName,n))) return -2;
    }
    entry->size=((ULONGLONG)f.nFileSizeHigh<<32)|f.nFileSizeLow;
    entry->created=pvStamp(f.ftCreationTime);
    entry->written=pvStamp(f.ftLastWriteTime);
    memcpy(path+prefix,f.cFileName,(n+1)*sizeof(*path));
    return (int)(prefix+n);
}

// Header reader for the catalog only. Decode always goes through WIC on a
// separately verified handle. No mappings, growing buffers, or pixel copies.
typedef struct {
    HANDLE file;
    ULONGLONG size, start;
    DWORD valid;
    BYTE block[1024];
} PVHeader;

static const BYTE *pvSlice(PVHeader *h, ULONGLONG at, unsigned count) {
    if (!count || count > sizeof(h->block) || at > h->size || count > h->size-at) return NULL;
    if (at >= h->start && count <= h->valid && at-h->start <= h->valid-count)
        return h->block + (size_t)(at-h->start);
    LARGE_INTEGER offset;
    offset.QuadPart = (LONGLONG)at;
    if (at && !SetFilePointerEx(h->file, offset, NULL, FILE_BEGIN)) return NULL;
    h->start = at;
    h->valid = 0;
    if (!ReadFile(h->file, h->block, sizeof(h->block), &h->valid, NULL) || h->valid < count) return NULL;
    return h->block;
}
static unsigned pvWord(const BYTE *p, BOOL little) {
    return little ? p[0]+256u*p[1] : p[1]+256u*p[0];
}
static DWORD pvLong(const BYTE *p, BOOL little) {
    unsigned a=pvWord(p,little), b=pvWord(p+2,little);
    return little ? a+(b<<16) : b+(a<<16);
}
// APP1 may also contain XMP. Offsets in IFD0 are relative to TIFF and
// must not lead out of this APP1, even into another valid file segment.
static unsigned pvOrientation(PVHeader *h, ULONGLONG base, unsigned len) {
    if (len<16) return 0;
    const BYTE *head=pvSlice(h,base,14);
    if (!head || memcmp(head,"Exif\0\0",6)) return 0;
    BOOL le=head[6]=='I' && head[7]=='I';
    if ((!le && !(head[6]=='M' && head[7]=='M')) || pvWord(head+8,le)!=42) return 0;
    DWORD delta=pvLong(head+10,le);
    if (delta<8 || delta>len-8) return 0;
    unsigned pos=delta+6;
    const BYTE *size=pvSlice(h,base+pos,2);
    if (!size) return 0;
    unsigned entries=pvWord(size,le);
    pos+=2;
    for (unsigned i=0; i<entries && len-pos>=12; ++i,pos+=12) {
        const BYTE *e=pvSlice(h,base+pos,12);
        if (!e) break;
        if (pvWord(e,le)==0x112 && pvWord(e+2,le)==3 && pvLong(e+4,le)==1) {
            unsigned value=pvWord(e+8,le);
            if (value>=1 && value<=8) return value;
        }
    }
    return 0;
}
static BOOL pvStillSize(PVHeader *h, BOOL png, UINT *width, UINT *height, UINT *orientation) {
    const BYTE *start=pvSlice(h,0,24);
    if (!start) return FALSE;
    *orientation=1;
    if (png) {
        if (memcmp(start,"\x89PNG\r\n\x1a\n\0\0\0\rIHDR",16)) return FALSE;
        *width=pvLong(start+16,FALSE);
        *height=pvLong(start+20,FALSE);
        return *width && *height && *width<=INT_MAX && *height<=INT_MAX;
    }
    if (pvWord(start,FALSE)!=0xffd8) return FALSE;
    ULONGLONG pos=2;
    unsigned orientationValue=0;
    for (int i=0; i<256; ++i) {
        const BYTE *marker=pvSlice(h,pos,4);
        if (!marker || marker[0]!=255) return FALSE;
        unsigned code=marker[1];
        if (code==255) {++pos;continue;}
        if (code==0xda || code==0xd9 || code==0) return FALSE;
        unsigned length=pvWord(marker+2,FALSE);
        pos+=4;
        if (length<2 || length-2>h->size-pos) return FALSE;
        length-=2;
        if (code==0xe1 && !orientationValue) orientationValue=pvOrientation(h,pos,length);
        if (code>=0xc0 && code<=0xcf && code!=0xc4 && code!=0xc8 && code!=0xcc) {
            if (length<5) return FALSE;
            const BYTE *p=pvSlice(h,pos,5);
            if (!p) return FALSE;
            *width=pvWord(p+3,FALSE);
            *height=pvWord(p+1,FALSE);
            *orientation=orientationValue ? orientationValue : 1;
            return *width && *height;
        }
        pos+=length;
    }
    return FALSE;
}
__declspec(dllexport) BOOL WINAPI PV_CatalogStill(LPCWSTR path, BOOL png,
    BY_HANDLE_FILE_INFORMATION *info, UINT *width, UINT *height, UINT *orientation) {
    if (!path || !info || !width || !height || !orientation) return FALSE;
    *width=*height=*orientation=0;
    const DWORD skip=FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|
        FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if (f==INVALID_HANDLE_VALUE) return FALSE;
    PVHeader header={0};
    BOOL ok=FALSE;
    if (GetFileType(f)==FILE_TYPE_DISK && GetFileInformationByHandle(f,info) && !(info->dwFileAttributes&skip)) {
        header.file=f;
        header.size=((ULONGLONG)info->nFileSizeHigh<<32)|info->nFileSizeLow;
        ok=pvStillSize(&header,png,width,height,orientation);
    }
    SecureZeroMemory(header.block,sizeof(header.block));
    CloseHandle(f);
    return ok;
}
