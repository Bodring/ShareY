#pragma once
#include <wincrypt.h>

// Bind the opt-in retention ledger to the exact gallery bytes, without
// changing either U5 file format. This is a consistency check, not a secret.
typedef struct { BYTE tag[8],digest[32]; } AlBinding;
static const BYTE alBindingTag[]="SYGAL001";
static const BYTE alPendingTag[]="SYTMP001";

static BOOL alSha256(HANDLE file,const void *data,DWORD bytes,BYTE digest[32]){
    HCRYPTPROV provider=0;HCRYPTHASH hash=0;
    if(!CryptAcquireContextW(&provider,NULL,MS_ENH_RSA_AES_PROV_W,PROV_RSA_AES,CRYPT_VERIFYCONTEXT|CRYPT_SILENT))return FALSE;
    BOOL ok=CryptCreateHash(provider,CALG_SHA_256,0,0,&hash);
    if(ok&&file){
        LARGE_INTEGER start={0};
        ok=SetFilePointerEx(file,start,NULL,FILE_BEGIN);
        BYTE block[16384];DWORD n;
        while(ok&&bytes){
            ok=ReadFile(file,block,min(bytes,(DWORD)sizeof(block)),&n,NULL)&&n&&CryptHashData(hash,block,n,0);
            if(ok)bytes-=n;
        }
    }else if(ok)ok=CryptHashData(hash,data,bytes,0);
    DWORD size=32;
    ok=ok&&CryptGetHashParam(hash,HP_HASHVAL,digest,&size,0)&&size==32;
    if(hash)CryptDestroyHash(hash);
    CryptReleaseContext(provider,0);return ok;
}
static BOOL alBindingPath(WCHAR path[MAX_PATH]){
    return alSafeDir(dataDir)&&SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s\\captures-v1.sha256",dataDir));
}
// Keep ordinary edits independent of a dormant marker in an empty queue.
static BOOL alHasRetentionRows(void){
    WCHAR path[MAX_PATH];WIN32_FILE_ATTRIBUTE_DATA q;
    if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\captures-v1.bin",dataDir)))return TRUE;
    if(!GetFileAttributesExW(path,GetFileExInfoStandard,&q))return GetLastError()!=ERROR_FILE_NOT_FOUND;
    return q.nFileSizeHigh||q.nFileSizeLow>2*sizeof(DWORD); // v1 header is magic + count
}
// 0 = missing, 1 = valid, 2 = pending, -1 = unrecognized, -2 = inaccessible.
static int alReadBinding(AlBinding *value){
    WCHAR path[MAX_PATH];if(!alBindingPath(path))return -2;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(f==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND?0:-2;
    BY_HANDLE_FILE_INFORMATION info;DWORD n;
    BOOL ok=GetFileInformationByHandle(f,&info)&&info.nNumberOfLinks==1&&!info.nFileSizeHigh&&info.nFileSizeLow==sizeof(*value)&&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE))&&
        ReadFile(f,value,sizeof(*value),&n,NULL)&&n==sizeof(*value);
    CloseHandle(f);if(!ok)return -1;
    if(!memcmp(value->tag,alBindingTag,sizeof(value->tag)))return 1;
    return !memcmp(value->tag,alPendingTag,sizeof(value->tag))?2:-1;
}
static BOOL alWriteBinding(const AlBinding *before,const AlBinding *after){
    WCHAR path[MAX_PATH],tmp[MAX_PATH];
    if(!alBindingPath(path)||FAILED(StringCchPrintfW(tmp,MAX_PATH,L"%s.%lu.tmp",path,GetCurrentProcessId())))return FALSE;
    HANDLE f=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return FALSE;
    DWORD n;BOOL ok=WriteFile(f,after,sizeof(*after),&n,NULL)&&n==sizeof(*after)&&FlushFileBuffers(f);
    if(!CloseHandle(f))ok=FALSE;
    AlBinding current;
    if(ok&&before)ok=alReadBinding(&current)>0&&!memcmp(before,&current,sizeof(current));
    if(ok&&MoveFileExW(tmp,path,MOVEFILE_WRITE_THROUGH|(before?MOVEFILE_REPLACE_EXISTING:0)))return TRUE;
    DeleteFileW(tmp);return FALSE;
}
static BOOL alHashIndex(LPCWSTR path,const AlIndexStamp *expected,AlBinding *value){
    HANDLE file;AlIndexStamp stamp;
    if(!alOpenIndex(path,&file,&stamp)||!stamp.present)return FALSE;
    memcpy(value->tag,alBindingTag,sizeof(value->tag));
    BOOL ok=(!expected||!memcmp(expected,&stamp,sizeof(stamp)))&&alSha256(file,NULL,stamp.bytes,value->digest);
    CloseHandle(file);return ok;
}
