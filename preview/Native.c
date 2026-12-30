// The stable application's actual worker, editor, hotkey and tray code.
#include "tray.c"

__declspec(dllexport) int WINAPI PV_Start(PVCallback callback,LPCWSTR args,BOOL quiet){
    pvNotify=callback;pvIsTest=quiet;
    int result=wWinMain(GetModuleHandleW(NULL),NULL,(LPWSTR)args,SW_HIDE);
    pvEnd();pvNotify=NULL;
    return result;
}
__declspec(dllexport) BOOL WINAPI PV_Send(int op,int a,int b,INT_PTR handle,LPCWSTR text){
    size_t length=0;
    if(text&&FAILED(StringCchLengthW(text,8193,&length)))return FALSE;
    PVRequest *item=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(*item)+length*sizeof(WCHAR));
    if(!item)return FALSE;
    item->op=op;item->a=a;item->b=b;item->handle=handle;item->textLength=length;
    if(length)CopyMemory(item->text,text,length*sizeof(WCHAR));
    AcquireSRWLockExclusive(&pvLock);
    BOOL ok=pvHost&&pvCount<128&&PostMessageW(pvHost,PV_DISPATCH,0,0);
    if(ok){
        if(pvTail)pvTail->next=item;else pvHead=item;
        pvTail=item;pvCount++;
    }
    ReleaseSRWLockExclusive(&pvLock);
    if(!ok)pvFreeRequest(item);
    return ok;
}


// An anonymous section is passed only to the bundled worker, as in StorageUI.h.
// Neither credentials nor destinations are program arguments or file names.
__declspec(dllexport) int WINAPI PV_Store(StorageExchange *request,int *counts,HANDLE cancel){
    if(!request||!counts||request->op<1||request->op>7)return 9;
    BOOL preview=request->op==3;
    if(preview&&(!cancel||WaitForSingleObject(cancel,0)!=WAIT_TIMEOUT))return 12;
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,FALSE};
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,16384,NULL);
    StorageExchange *s=map?MapViewOfFile(map,FILE_MAP_WRITE,0,0,16384):NULL;
    if(!s){if(map)CloseHandle(map);return 9;}
    *s=*request;
    SecureZeroMemory(request->secret,sizeof(request->secret));
    WCHAR cmd[MAX_PATH+96];
    StringCchPrintfW(cmd,ARRAYSIZE(cmd),L"\"%s\" --storage %llu",engine,(unsigned long long)(UINT_PTR)map);
    STARTUPINFOEXW si={0};si.StartupInfo.cb=sizeof(si);
    PROCESS_INFORMATION pi={0};SIZE_T size=0;BOOL ok=FALSE;
    InitializeProcThreadAttributeList(NULL,1,0,&size);
    si.lpAttributeList=HeapAlloc(GetProcessHeap(),0,size);
    HANDLE tree=NULL;
    if(preview){
        tree=CreateJobObjectW(NULL,NULL);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit={0};limit.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(tree&&!SetInformationJobObject(tree,JobObjectExtendedLimitInformation,&limit,sizeof(limit))){CloseHandle(tree);tree=NULL;}
    }
    if((!preview||tree)&&si.lpAttributeList&&InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)){
        ok=SetHandleInformation(map,HANDLE_FLAG_INHERIT,HANDLE_FLAG_INHERIT)&&
           UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&map,sizeof(map),NULL,NULL)&&
           CreateProcessW(engine,cmd,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW|(preview?CREATE_SUSPENDED:0),NULL,NULL,&si.StartupInfo,&pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    if(si.lpAttributeList)HeapFree(GetProcessHeap(),0,si.lpAttributeList);
    CloseHandle(map);
    DWORD result=9;
    if(ok){
        if(preview&&(!AssignProcessToJobObject(tree,pi.hProcess)||ResumeThread(pi.hThread)==(DWORD)-1)){
            TerminateProcess(pi.hProcess,9);
        }
        CloseHandle(pi.hThread);
        HANDLE wait[2]={pi.hProcess,cancel};
        DWORD state=WaitForMultipleObjects(preview?2:1,wait,FALSE,preview?190000:125000);
        if(state!=WAIT_OBJECT_0){
            if(preview)TerminateJobObject(tree,12);
            else TerminateProcess(pi.hProcess,3);
            WaitForSingleObject(pi.hProcess,4000);
            result=state==WAIT_OBJECT_0+1?12:3;
        }else if(GetExitCodeProcess(pi.hProcess,&result)&&!result&&request->op==1){
            SecureZeroMemory(s->secret,sizeof(s->secret));
            *request=*s;CopyMemory(counts,((BYTE*)s)+15000,3*sizeof(int));
        }
        CloseHandle(pi.hProcess);
    }
    if(tree)CloseHandle(tree);
    SecureZeroMemory(s,16384);UnmapViewOfFile(s);
    return result;
}
// The caller holds the opened, validated file throughout the operation.
// Recheck its identity against the shell target immediately before recycling.
__declspec(dllexport) int WINAPI PV_Recycle(HANDLE file,LPCWSTR path,LPCWSTR root){
    BY_HANDLE_FILE_INFORMATION f={0};
    AlRecord r={0};
    if(!path||!root||!file||!GetFileInformationByHandle(file,&f)||
       !alIdentifyAt(path,&r,root)||f.dwVolumeSerialNumber!=r.volume||f.nFileIndexHigh!=r.high||
       f.nFileIndexLow!=r.low||f.nFileSizeHigh||f.nFileSizeLow!=r.bytes||f.nNumberOfLinks!=1||
       CompareFileTime(&f.ftLastWriteTime,(const FILETIME*)&r.written)||
       CompareFileTime(&f.ftCreationTime,(const FILETIME*)&r.created))return 0;
#if defined(PREVIEW_TEST)
    // This branch never calls the shell, even if a fixture is misconfigured.
    // Check the same COM apartment that the real recycle operation needs.
    if(!alUnchangedAt(&r,root)||FAILED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)))return 0;
    CoUninitialize();
    return 2;
#else
    return alTrashAt(&r,0,TRUE,root)?1:0;
#endif
}


// The editor accepts just one inherited anonymous, read-only section.
// Use the same mapping for named files and owned, unsaved PNGs.
static BOOL pvEditSection(HANDLE mapping,DWORD length,DWORD tool,UINT64 source,UINT64 version){
    if(tool>2)return FALSE;
#ifdef PREVIEW_TEST
    if(pvIsTest){
        HANDLE test=NULL;BOOL ok=FALSE;
        if(!cardBase&&DuplicateHandle(GetCurrentProcess(),mapping,GetCurrentProcess(),&test,FILE_MAP_READ,FALSE,0)){
            WCHAR args[128];
            StringCchPrintfW(args,ARRAYSIZE(args),L"--edit-shot %llu 0 %lu %lu",(UINT64)(UINT_PTR)test,length,tool);
            ok=mapCardArgument(args)&&cardTool==tool;
            if(cardBase){GlobalFree(cardBase);cardBase=NULL;}
            cardTool=0;
        }
        return ok;
    }
#endif
    WCHAR exe[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    return n&&n<MAX_PATH&&editMappedTool(exe,mapping,0,length,tool,source,version);
}
__declspec(dllexport) BOOL WINAPI PV_EditFile(HANDLE file,DWORD tool,UINT64 source,UINT64 version){
    BY_HANDLE_FILE_INFORMATION info;LARGE_INTEGER size;
    if(tool>2||!file||GetFileType(file)!=FILE_TYPE_DISK||!GetFileInformationByHandle(file,&info)||
       (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE))||
       !GetFileSizeEx(file,&size)||size.QuadPart<33||size.QuadPart>256ll*1024*1024)return FALSE;
    HANDLE mapping=CreateFileMappingW(file,NULL,PAGE_READONLY,0,0,NULL);
    if(!mapping)return FALSE;
    const BYTE *view=MapViewOfFile(mapping,FILE_MAP_READ,0,0,8);
    BOOL ok=view&&(!memcmp(view,"\x89PNG\r\n\x1a\n",8)||!memcmp(view,"\xff\xd8\xff",3));
    if(view)UnmapViewOfFile(view);
    if(ok)ok=pvEditSection(mapping,size.LowPart,tool,source,version);
    CloseHandle(mapping);return ok;
}
__declspec(dllexport) BOOL WINAPI PV_EditPng(const BYTE *png,UINT length,DWORD sequence,DWORD tool){
    if(tool>2||!png||length<33||length>64u*1024*1024||!sequence||memcmp(png,"\x89PNG\r\n\x1a\n",8))return FALSE;
    HANDLE mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,length,NULL);
    if(!mapping)return FALSE;
    BOOL ok=FALSE;
    BYTE *view=MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,length);
    if(view){
        CopyMemory(view,png,length);
        UnmapViewOfFile(view);
#ifdef PREVIEW_TEST
        if(pvIsTest)ok=pvEditSection(mapping,length,tool,0,0);
        else
#endif
        if(GetClipboardSequenceNumber()==sequence)ok=pvEditSection(mapping,length,tool,0,0);
    }
    CloseHandle(mapping);
    return ok;
}

// A preview must not switch the tray's selected pack. Reuse the stateless
// Windows glyph rasterizer on a separate DIB owned by this call.
__declspec(dllexport) BOOL WINAPI PV_Symbol(LPCWSTR name,int size,COLORREF ink,BYTE *dest,int stride){
    if(!name||!*name||!dest||size<1||size>128||stride!=size*4)return FALSE;
    int id=-1;
    for(int i=0;i<NROLE;i++){
        LPCWSTR slash=wcschr(roles[i].key,L'/');
        if(slash&&!lstrcmpW(slash+1,name)){id=i;break;}
    }
    if(id<0)return FALSE;
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=size,.biHeight=-size,.biPlanes=1,.biBitCount=32}};
    BYTE *pixels=NULL;
    HBITMAP tile=CreateDIBSection(NULL,&info,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
    if(!tile)return FALSE;
    BOOL ok=pixels&&windowsTile(id,tile,pixels,size,ink);
    if(ok)CopyMemory(dest,pixels,(SIZE_T)stride*size);
    DeleteObject(tile);return ok;
}
