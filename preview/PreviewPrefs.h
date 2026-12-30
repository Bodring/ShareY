#pragma once
// Private to Preview. The installed application and the native fixture keep
// their own profile paths. No automatic lookup outside this copy's Data.
enum { PV_PREF_CAP=32768, PV_PREF_EXTRA=128 };
typedef struct {DWORD volume,high,low;} PVFileId;
typedef struct {BYTE *data;DWORD length;PVFileId id;BOOL oversized;} PVPrefsFile;
static PVPrefsFile pvActivePrefs;
static BOOL pvProfileExists(void){return pvActivePrefs.data!=NULL;}
static BOOL pvFileIdEqual(PVFileId a,PVFileId b){
    return a.volume==b.volume&&a.high==b.high&&a.low==b.low;
}
static HANDLE pvPrefsDir(BOOL create){
    WCHAR path[MAX_PATH];
    if(FAILED(StringCchCopyW(path,MAX_PATH,dataDir))||!PathRemoveFileSpecW(path))return INVALID_HANDLE_VALUE;
    do{
        DWORD attr=GetFileAttributesW(path);
        if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||
           (attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)))return INVALID_HANDLE_VALUE;
    }while(PathRemoveFileSpecW(path)&&!PathIsRootW(path));
    if(create&&!CreateDirectoryW(dataDir,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS)return INVALID_HANDLE_VALUE;
    HANDLE dir=CreateFileW(dataDir,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(dir!=INVALID_HANDLE_VALUE){
        BY_HANDLE_FILE_INFORMATION info;
        if(!GetFileInformationByHandle(dir,&info)||(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))||
           !(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){CloseHandle(dir);return INVALID_HANDLE_VALUE;}
    }
    return dir;
}
// Missing is distinct from inaccessible, too large, or redirected.
static BOOL pvReadPrefsFile(LPCWSTR path,PVPrefsFile *out){
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(f==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND;
    BY_HANDLE_FILE_INFORMATION i;DWORD n=0;
    BOOL ok=GetFileType(f)==FILE_TYPE_DISK&&GetFileInformationByHandle(f,&i)&&i.nNumberOfLinks==1&&
        !(i.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DIRECTORY));
    if(ok&&(i.nFileSizeHigh||i.nFileSizeLow>(PV_PREF_CAP+PV_PREF_EXTRA)*sizeof(WCHAR))){
        out->oversized=TRUE;ok=FALSE;
    }
    if(ok){
        out->length=i.nFileSizeLow;out->id=(PVFileId){i.dwVolumeSerialNumber,i.nFileIndexHigh,i.nFileIndexLow};
        out->data=calloc(1,out->length+sizeof(WCHAR));
        ok=out->data&&ReadFile(f,out->data,out->length,&n,NULL)&&n==out->length;
        if(!ok){free(out->data);out->data=NULL;}
    }
    CloseHandle(f);return ok;
}
static BOOL pvSamePrefs(LPCWSTR path,const PVPrefsFile *before){
    PVPrefsFile now={0};
    if(!pvReadPrefsFile(path,&now))return FALSE;
    BOOL same=before->data?now.data&&pvFileIdEqual(before->id,now.id)&&now.length==before->length&&
        !memcmp(now.data,before->data,now.length):!now.data;
    free(now.data);return same;
}
// Create a new sibling, never truncate an existing temporary name. Both
// cleanup and rename operate on the handle that received the complete bytes.
static void pvDiscardPrefs(HANDLE f){
    FILE_DISPOSITION_INFO info={TRUE};
    SetFileInformationByHandle(f,FileDispositionInfo,&info,sizeof(info));CloseHandle(f);
}
static HANDLE pvStagePrefs(const void *data,DWORD length,PVFileId *id){
    HANDLE f=INVALID_HANDLE_VALUE;
    for(int i=0;i<8;i++){
        WCHAR name[MAX_PATH];
        if(FAILED(StringCchPrintfW(name,MAX_PATH,L"%s\\~%08lX.tmp",dataDir,(GetTickCount()^GetCurrentProcessId())+i)))return f;
        f=CreateFileW(name,GENERIC_WRITE|DELETE,FILE_SHARE_READ,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(f!=INVALID_HANDLE_VALUE)break;
        if(GetLastError()!=ERROR_FILE_EXISTS)return f;
    }
    if(f==INVALID_HANDLE_VALUE)return f;
    DWORD n;BY_HANDLE_FILE_INFORMATION info;
    if(!WriteFile(f,data,length,&n,NULL)||n!=length||!FlushFileBuffers(f)||!GetFileInformationByHandle(f,&info)){
        pvDiscardPrefs(f);return INVALID_HANDLE_VALUE;
    }
    if(id)*id=(PVFileId){info.dwVolumeSerialNumber,info.nFileIndexHigh,info.nFileIndexLow};
    return f;
}
static BOOL pvInstallPrefs(HANDLE f,LPCWSTR target,const PVPrefsFile *before){
    struct {FILE_RENAME_INFO info;WCHAR space[MAX_PATH];} dest={0};
    DWORD bytes=(DWORD)(lstrlenW(target)*sizeof(WCHAR));
    dest.info.ReplaceIfExists=before->data!=NULL;dest.info.FileNameLength=bytes;
    CopyMemory(dest.info.FileName,target,bytes);
    for(int i=0;i<5;i++){
        if(!pvSamePrefs(target,before))break;
        if(SetFileInformationByHandle(f,FileRenameInfo,&dest,sizeof(dest))){CloseHandle(f);return TRUE;}
        DWORD err=GetLastError();
        if(i==4||(err!=ERROR_SHARING_VIOLATION&&err!=ERROR_LOCK_VIOLATION&&err!=ERROR_ACCESS_DENIED))break;
        Sleep(4u<<i);
    }
    pvDiscardPrefs(f);return FALSE;
}
static BOOL pvWriteSide(LPCWSTR target,const PVPrefsFile *old,const void *bytes,DWORD length){
    HANDLE f=pvStagePrefs(bytes,length,NULL);
    return f!=INVALID_HANDLE_VALUE&&pvInstallPrefs(f,target,old);
}
// Treat legacy ANSI files the same way as GetPrivateProfileStringW. The
// normal Preview file is UTF-16LE with a BOM and at most 12,288 characters.
static BOOL pvUTF8Prefs(const PVPrefsFile *file){
    return file->length>=3&&!memcmp(file->data,"\xEF\xBB\xBF",3);
}
static BOOL pvAmbiguousPrefs(const PVPrefsFile *file){
    const BYTE *b=file->data;DWORD n=file->length;
    if(GetACP()==CP_UTF8||pvUTF8Prefs(file)||(n>=2&&b[0]==0xff&&b[1]==0xfe))return FALSE;
    for(DWORD i=0;i<n;i++)if(b[i]>=128)
        return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(LPCSTR)b,n,NULL,0)>0;
    return FALSE;
}
static WCHAR *pvPrefsText(const PVPrefsFile *file,BOOL *broken){
    DWORD n=file->length;const BYTE *b=file->data;
    *broken=FALSE;
    if(!n){*broken=TRUE;return NULL;}
    if(n>=2&&b[0]==0xff&&b[1]==0xfe){
        LPCWSTR w=(LPCWSTR)b;
        if(n%2||n==2||wcslen(w)!=n/2||!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w,n/2,NULL,0,NULL,NULL)){
            *broken=TRUE;return NULL;
        }
        return _wcsdup(w);
    }
    if(n>=2&&b[0]==0xfe&&b[1]==0xff)return NULL;
    if(memchr(b,0,n)){
        // A file with no BOM might be plain UTF-16 from another editor.
        for(DWORD i=0;i<n;i++)if(b[i])return NULL;
        *broken=TRUE;return NULL;
    }
    BOOL utf8=pvUTF8Prefs(file);
    if(utf8){n-=3;b+=3;}
    if(n>=PV_PREF_CAP)return NULL;
    WCHAR *w=calloc(n+2,sizeof(WCHAR));
    if(w){
        w[0]=0xfeff;
        if(!MultiByteToWideChar(utf8?CP_UTF8:CP_ACP,MB_ERR_INVALID_CHARS,(LPCSTR)b,n,w+1,n)){
            free(w);return NULL;
        }
    }
    return w;
}
static BOOL pvRenderedKey(LPCWSTR text,LPCWSTR key,int count){
    if(text)while(*text){
        LPCWSTR end=wcschr(text,L'\n');
        if(!end)break;
        if(end-text>count&&text[count]==L'='&&CompareStringOrdinal(text,count,key,count,TRUE)==CSTR_EQUAL)return TRUE;
        text=end+1;
    }
    return FALSE;
}
// Keep unknown fields and other sections. Compare against both serializations
// so deleting a preset or a conditional appearance field really removes it.
static BOOL pvMergePrefs(LPCWSTR old,LPCWSTR prior,LPCWSTR next,WCHAR *out,BOOL identify){
    BOOL seen=FALSE,lite=FALSE,field=FALSE,ok=TRUE;
    WCHAR *extra=out?calloc(PV_PREF_CAP,sizeof(WCHAR)):NULL;
    if(out&&(!extra||FAILED(StringCchCopyW(out,PV_PREF_CAP,next)))){free(extra);return FALSE;}
    for(LPCWSTR p=old+1;*p;){
        LPCWSTR a=p,b=p+wcscspn(p,L"\r\n"),start=p;
        p=b;if(*p=='\r')p++;if(*p=='\n')p++;
        while(a<b&&(*a==' '||*a=='\t'))a++;
        while(b>a&&(b[-1]==' '||b[-1]=='\t'))b--;
        if(a<b&&*a=='['){
            if(b[-1]!=']'){ok=FALSE;break;}
            lite=b-a==6&&CompareStringOrdinal(a,6,L"[Lite]",6,TRUE)==CSTR_EQUAL;
            if(lite){if(seen){ok=FALSE;break;}seen=TRUE;continue;}
        }else if(lite&&a<b&&*a!=';'&&*a!='#'){
            LPCWSTR end=a;while(end<b&&*end!='=')end++;
            if(end==b||end==a){ok=FALSE;break;}
            while(end>a&&(end[-1]==' '||end[-1]=='\t'))end--;
            int size=(int)(end-a);
            if(!field){
                field=!identify||CompareStringOrdinal(a,size,L"Folder",-1,TRUE)==CSTR_EQUAL||
                    CompareStringOrdinal(a,size,L"PreviewWidth",-1,TRUE)==CSTR_EQUAL;
                for(int i=0;!field&&i<NSET;i++)field=CompareStringOrdinal(a,size,meta[i].key,-1,TRUE)==CSTR_EQUAL;
            }
            if(out&&(pvRenderedKey(next,a,size)||pvRenderedKey(prior,a,size)))continue;
        }
        if(out&&FAILED(StringCchCatNW(lite?out:extra,PV_PREF_CAP,start,p-start))){ok=FALSE;break;}
    }
    if(ok&&out&&*extra){
        size_t n=wcslen(out);
        if(n&&out[n-1]!='\n'&&out[n-1]!='\r')ok=SUCCEEDED(StringCchCatW(out,PV_PREF_CAP,L"\r\n"));
        if(ok)ok=SUCCEEDED(StringCchCatW(out,PV_PREF_CAP,extra));
    }
    free(extra);return ok&&seen&&field;
}
// A readable previous INI plus a comment, bound to the replacement's file
// identity. The checksum detects accidental damage, it is not authentication.
static DWORD pvPrefsCheck(LPCWSTR text){
    DWORD hash=2166136261u;
    while(*text){hash^=*text++;hash*=16777619u;}
    return hash;
}
static BOOL pvStampPrefs(WCHAR *stamp,LPCWSTR text,PVFileId id,PVFileId from){
    // Either identity is legitimate if power fails between the two renames.
    return SUCCEEDED(StringCchPrintfW(stamp,PV_PREF_EXTRA,L"\r\n;ShareY Preview 2 %08lX-%08lX-%08lX %08lX-%08lX %08lX %08lX\r\n",
        id.volume,id.high,id.low,from.high,from.low,(DWORD)wcslen(text),pvPrefsCheck(text)));
}
static BOOL pvPreviousPrefs(const PVPrefsFile *file,const PVFileId *owner){
    if(file->length%2||file->length<4||*(WCHAR*)file->data!=0xfeff)return FALSE;
    WCHAR *text=(WCHAR*)file->data,*tail=wcsrchr(text,';'),stamp[PV_PREF_EXTRA];
    PVFileId id,from;
    if(!tail||tail-text<3||wcslen(text)!=file->length/2||
       swscanf(tail,L";ShareY Preview 2 %8lx-%8lx-%8lx %8lx-%8lx",&id.volume,&id.high,&id.low,&from.high,&from.low)!=5)return FALSE;
    from.volume=id.volume;
    if(owner&&(!(owner->high||owner->low)||(!pvFileIdEqual(id,*owner)&&!pvFileIdEqual(from,*owner))))return FALSE;
    tail-=2;
    if(tail[0]!='\r'||tail[1]!='\n')return FALSE;
    *tail=0;
    BOOL ok=pvStampPrefs(stamp,text,id,from)&&!wcscmp(tail+1,stamp+1)&&pvMergePrefs(text,NULL,NULL,NULL,FALSE);
    if(!owner||!ok)*tail='\r';
    return ok;
}
// Ordinary .bak/.bad files belong to the user. A damaged or unfamiliar
// private backup is never overwritten. Allow exactly one alternate slot.
static BOOL pvBackupPath(WCHAR *path,int slot){
    return SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s.sharey-bak%s",ini,slot?L"2":L""));
}
static BOOL pvBackupPrefs(LPCWSTR old,PVFileId replacement){
    WCHAR path[MAX_PATH],stamp[PV_PREF_EXTRA];
    if(!pvStampPrefs(stamp,old,replacement,pvActivePrefs.id))return FALSE;
    for(int slot=0;slot<2;slot++){
        PVPrefsFile backup={0};
        if(!pvBackupPath(path,slot)||!pvReadPrefsFile(path,&backup)){
            if(backup.oversized)continue;
            return FALSE;
        }
        if(backup.data&&!pvPreviousPrefs(&backup,NULL)){free(backup.data);continue;}
        WCHAR *body=calloc(PV_PREF_CAP+PV_PREF_EXTRA,sizeof(WCHAR));
        BOOL ok=body&&SUCCEEDED(StringCchPrintfW(body,PV_PREF_CAP+PV_PREF_EXTRA,L"%s%s",old,stamp))&&
            pvWriteSide(path,&backup,body,(DWORD)(wcslen(body)*sizeof(WCHAR)));
        free(body);free(backup.data);return ok;
    }
    return FALSE;
}
static BOOL pvSaveDamaged(void){
    WCHAR bad[MAX_PATH];
    PVPrefsFile old={0};
    if(FAILED(StringCchPrintfW(bad,MAX_PATH,L"%s.sharey-bad",ini))||!pvReadPrefsFile(bad,&old))return FALSE;
    // A failed rename can leave a complete archive. Retry with that same
    // archive but never overwrite different data that happens to be here.
    BOOL ok=old.data?old.length==pvActivePrefs.length&&!memcmp(old.data,pvActivePrefs.data,old.length):
        pvWriteSide(bad,&old,pvActivePrefs.data,pvActivePrefs.length);
    free(old.data);return ok;
}
static BOOL pvCommitPrefs(WCHAR **text,LPCWSTR previous){
    DWORD length=(DWORD)(wcslen(*text)*sizeof(WCHAR));
    if(!pvSamePrefs(ini,&pvActivePrefs))return FALSE;
    if(pvProfileExists()&&pvActivePrefs.length==length&&!memcmp(pvActivePrefs.data,*text,length))return TRUE;
    HANDLE guard=INVALID_HANDLE_VALUE;
    if(pvProfileExists()){
        for(int i=0;i<5;i++){
            guard=CreateFileW(ini,GENERIC_READ|DELETE,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
            if(guard!=INVALID_HANDLE_VALUE)break;
            if(i==4||GetLastError()!=ERROR_SHARING_VIOLATION)return FALSE;
            Sleep(4u<<i);
        }
        BY_HANDLE_FILE_INFORMATION info;
        if(!GetFileInformationByHandle(guard,&info)||(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_READONLY))||
           !pvSamePrefs(ini,&pvActivePrefs)){CloseHandle(guard);return FALSE;}
    }
    PVFileId id;
    HANDLE f=pvStagePrefs(*text,length,&id);
    BOOL ok=f!=INVALID_HANDLE_VALUE;
    if(ok&&pvProfileExists()&&!(previous?pvBackupPrefs(previous,id):pvSaveDamaged())){
        pvDiscardPrefs(f);ok=FALSE;
    }
    if(guard!=INVALID_HANDLE_VALUE)CloseHandle(guard);
    if(ok)ok=pvInstallPrefs(f,ini,&pvActivePrefs);
    if(ok){
        free(pvActivePrefs.data);pvActivePrefs=(PVPrefsFile){(BYTE*)*text,length,id,FALSE};*text=NULL;
        WritePrivateProfileStringW(NULL,NULL,NULL,ini);
        guideLoaded=guideUses;
    }
    return ok;
}
static BOOL pvStorePrefs(LPCWSTR fields,BOOL full){
    // Win32 interprets unmarked text in the current system codepage. Do
    // not overwrite multibyte text that could also be valid BOM-less UTF-8.
    if(pvProfileExists()&&pvAmbiguousPrefs(&pvActivePrefs))return FALSE;
    HANDLE dir=pvPrefsDir(FALSE);
    if(dir==INVALID_HANDLE_VALUE)return FALSE;
    WCHAR *out=calloc(PV_PREF_CAP,sizeof(WCHAR)),prior[12288],*old=NULL;
    BOOL broken,ok=FALSE;
    if(out){
        if(pvProfileExists()){
            old=pvPrefsText(&pvActivePrefs,&broken);
            ok=old&&(!full||pvFormatPrefs(&cfg,prior,ARRAYSIZE(prior)))&&
                pvMergePrefs(old,full?prior:NULL,fields,out,FALSE);
        }else ok=full&&SUCCEEDED(StringCchCopyW(out,PV_PREF_CAP,fields));
        if(ok)ok=pvCommitPrefs(&out,old);
    }
    free(old);free(out);CloseHandle(dir);return ok;
}
// Do not materialize defaults or rewrite other choices just because a
// capture hint was shown and the application is closing.
static BOOL pvSaveHintUses(void){
    WCHAR field[64];
    return SUCCEEDED(StringCchPrintfW(field,ARRAYSIZE(field),L"\xFEFF[Lite]\r\nHoldHintUses=%d\r\n",guideUses))&&
        pvStorePrefs(field,FALSE);
}
static BOOL pvSafePrefs(LPCWSTR text,BOOL restoring){
    WCHAR *out=calloc(PV_PREF_CAP,sizeof(WCHAR));
    BOOL ok=out&&pvMergePrefs(text,NULL,L"\xFEFF[Lite]\r\nKeys=0\r\nExpireDays=0\r\nClearClipboard=0\r\n",out,!restoring)&&
        pvCommitPrefs(&out,restoring?NULL:text);
    free(out);return ok;
}
// Recover only an existing, unmistakably damaged file. Never resurrect a
// deleted profile or arm global hotkeys or scheduled cleanup on rollback.
static BOOL pvRecoverPrefs(void){
    WCHAR backup[MAX_PATH];
    for(int slot=0;slot<2;slot++){
        PVPrefsFile saved={0};
        if(!pvBackupPath(backup,slot)||!pvReadPrefsFile(backup,&saved)){
            if(saved.oversized)continue;
            return FALSE;
        }
        if(pvPreviousPrefs(&saved,&pvActivePrefs.id)){
            BOOL ok=pvSafePrefs((LPCWSTR)saved.data,TRUE);
            free(saved.data);return ok;
        }
        free(saved.data);
    }
    return FALSE;
}
static BOOL pvLoadPrefs(void){
    HANDLE dir=pvPrefsDir(TRUE);
    if(dir==INVALID_HANDLE_VALUE)return FALSE;
    free(pvActivePrefs.data);pvActivePrefs=(PVPrefsFile){0};
    BOOL ok=pvReadPrefsFile(ini,&pvActivePrefs);
    if(ok&&pvProfileExists()){
        BOOL broken;
        WCHAR *text=pvPrefsText(&pvActivePrefs,&broken);
        if(broken)ok=pvRecoverPrefs();
        else if(!text||wcslen(text)>=PV_PREF_CAP)ok=FALSE;
        // Win32 ignores the initial [Lite] section if a UTF-8 BOM precedes it.
        else if(pvUTF8Prefs(&pvActivePrefs))ok=pvSafePrefs(text,FALSE);
        else ok=pvMergePrefs(text,NULL,NULL,NULL,FALSE);
        free(text);
    }
    if(ok&&pvProfileExists()){
        HANDLE guard=CreateFileW(ini,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        ok=guard!=INVALID_HANDLE_VALUE&&pvSamePrefs(ini,&pvActivePrefs);
        if(ok)readPrefs();
        if(guard!=INVALID_HANDLE_VALUE)CloseHandle(guard);
    }else if(ok)readPrefs();
    CloseHandle(dir);return ok;
}
