#pragma once
// One explicitly requested copy. The destination belongs to the Windows
// picker, never to the archive scanner. No accounts or sync state in ShareY.
typedef struct {int n;SIZE_T chars;WCHAR *path[];} AlBatch;
static BOOL alPickingDestination;
static AlBatch *alSelectionSnapshot(AlFile *one){
    if(one){
        SIZE_T length=wcslen(one->path)+1;
        AlBatch *batch=calloc(1,sizeof(AlBatch)+sizeof(WCHAR*)+length*sizeof(WCHAR));
        if(!batch)return NULL;
        batch->n=1;batch->chars=length;batch->path[0]=(WCHAR*)(batch->path+1);
        memcpy(batch->path[0],one->path,length*sizeof(WCHAR));return batch;
    }
    if(!al||!al->selected)return NULL;
    int count=al->selected;
    if(count<1||(SIZE_T)count>(SIZE_MAX-sizeof(AlBatch))/sizeof(WCHAR*))return NULL;
    SIZE_T header=sizeof(AlBatch)+sizeof(WCHAR*)*count;
    SIZE_T chars=0,maximum=(SIZE_MAX-header)/sizeof(WCHAR);
    AlBatch *batch=NULL;
    for(int pass=0;pass<2;pass++){
        WCHAR *out=NULL;SIZE_T remaining=chars;
        if(pass){
            batch=calloc(1,header+sizeof(WCHAR)*chars);
            if(!batch)return NULL;
            batch->chars=chars;out=(WCHAR*)(batch->path+count);
        }
        for(int i=0;i<al->months;i++){
            AlMonth *m=al->w->months+i;if(!m->loaded)continue;
            for(int j=0;j<m->n;j++){
                AlFile *f=m->files+j;if(!f->selected)continue;
                size_t len=wcslen(f->path)+1;
                if(!pass){
                    if(len>maximum-chars)return NULL;
                    chars+=len;
                }
                else{
                    if(batch->n>=count||len>remaining){free(batch);return NULL;}
                    remaining-=len;
                    batch->path[batch->n++]=out;
                    memcpy(out,f->path,len*sizeof(WCHAR));out+=len;
                }
            }
        }
    }
    if(batch->n!=count){free(batch);return NULL;}
    return batch;
}
// Only query metadata when Send is requested. Nothing is cached per picture.
static BOOL alBatchSize(const AlBatch *batch,LONGLONG *size){
    *size=0;
    for(int i=0;i<batch->n;i++){
        WIN32_FILE_ATTRIBUTE_DATA fd;
        if(!alSafeFile(batch->path[i])||!GetFileAttributesExW(batch->path[i],GetFileExInfoStandard,&fd))return FALSE;
        ULONGLONG bytes=((ULONGLONG)fd.nFileSizeHigh<<32)|fd.nFileSizeLow;
        if(bytes>(ULONGLONG)(LLONG_MAX-*size))return FALSE;
        *size+=(LONGLONG)bytes;
    }
    return TRUE;
}
// Keep the last destination separate from both the capture directory and
// "Add folder". The picker shows the actual target before every copy.
static HRESULT alDestination(HWND owner,const AlBatch *batch,IShellItem **folder){
    static const GUID dialogId={0x7fcd2188,0x511b,0x48d0,{0xb9,0xcd,0x82,0xc5,0x2a,0x93,0xb7,0xea}};
    LONGLONG total;
    if(!alBatchSize(batch,&total))return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    IFileOpenDialog *pick=NULL;
    HRESULT hr=CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&pick);
    if(FAILED(hr))return hr;
    hr=IFileOpenDialog_SetClientGuid(pick,&dialogId);
    if(SUCCEEDED(hr))hr=IFileOpenDialog_SetOptions(pick,FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_DONTADDTORECENT);
    WCHAR title[192],size[64]={0};
    StrFormatByteSizeW(total,size,ARRAYSIZE(size));
    StringCchPrintfW(title,ARRAYSIZE(title),L"%s    ·    %s  %d    ·    %s",gw(GW_PICK),gw(GW_ACROSS),batch->n,size);
    IFileOpenDialog_SetTitle(pick,title);
    IFileOpenDialog_SetOkButtonLabel(pick,gw(GW_COPY));
    IFileDialogCustomize *extra=NULL;
    if(SUCCEEDED(IFileOpenDialog_QueryInterface(pick,&IID_IFileDialogCustomize,(void**)&extra))){
        WCHAR names[1024]={0};
        for(int i=0;i<min(3,batch->n);i++){
            if(i)StringCchCatW(names,ARRAYSIZE(names),L"   ·   ");
            StringCchCatW(names,ARRAYSIZE(names),PathFindFileNameW(batch->path[i]));
        }
        if(batch->n>3)StringCchCatW(names,ARRAYSIZE(names),L"   …");
        IFileDialogCustomize_AddText(extra,1,names);
        IFileDialogCustomize_AddText(extra,2,gw(GW_SYNC));
        if(batch->n>10||total>100LL*1024*1024)IFileDialogCustomize_AddText(extra,3,gw(GW_MANY));
        IFileDialogCustomize_Release(extra);
    }
    if(SUCCEEDED(hr))hr=IFileOpenDialog_Show(pick,owner);
    if(SUCCEEDED(hr))hr=IFileOpenDialog_GetResult(pick,folder);
    IFileOpenDialog_Release(pick);
    return hr;
}
static HRESULT alCopyToFolder(HWND owner,const AlBatch *batch,IShellItem *folder){
    IFileOperation *op=NULL;
    HRESULT hr=CoCreateInstance(&CLSID_FileOperation,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOperation,(void**)&op);
    if(FAILED(hr))return hr;
    // Ask Explorer to handle progress, cancellation and name conflicts.
    DWORD flags=FOF_RENAMEONCOLLISION|FOFX_PRESERVEFILEEXTENSIONS|FOF_NO_CONNECTED_ELEMENTS;
    if(testing)flags|=FOF_SILENT|FOF_NOERRORUI|FOFX_EARLYFAILURE;
    hr=IFileOperation_SetOperationFlags(op,flags);
    if(SUCCEEDED(hr))hr=IFileOperation_SetOwnerWindow(op,owner);
    for(int i=0;i<batch->n&&SUCCEEDED(hr);i++){
        LPCWSTR path=batch->path[i];
        if(!alSafeFile(path)){hr=HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);break;}
        IShellItem *src=NULL;
        hr=SHCreateItemFromParsingName(path,NULL,&IID_IShellItem,(void**)&src);
        if(SUCCEEDED(hr)){
            hr=IFileOperation_CopyItem(op,src,folder,NULL,NULL);
            IShellItem_Release(src);
        }
    }
    if(SUCCEEDED(hr)){
        hr=IFileOperation_PerformOperations(op);
        BOOL aborted=TRUE;
        if(SUCCEEDED(hr))hr=IFileOperation_GetAnyOperationsAborted(op,&aborted);
        if(SUCCEEDED(hr)&&aborted)hr=S_FALSE;
    }
    IFileOperation_Release(op);return hr;
}
static void alSendSelection(AlFile *one){
    if(testing||alPickingDestination||!al||(!one&&!al->selected))return;
    AlBatch *batch=alSelectionSnapshot(one);
    if(!batch){report(mainWnd,gw(GW_INCOMPLETE));return;}
    alClearCopy();alPickingDestination=TRUE;
    HWND owner=mainWnd;
    AlWorker *session=al->w;InterlockedIncrement(&session->refs);
    HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    IShellItem *folder=NULL;
    HRESULT hr=SUCCEEDED(init)?alDestination(owner,batch,&folder):init;
    if(folder){
        if(al&&al->w==session&&owner==mainWnd)hr=alCopyToFolder(owner,batch,folder);
        else hr=HRESULT_FROM_WIN32(ERROR_CANCELLED);
        IShellItem_Release(folder);
    }
    if(SUCCEEDED(init))CoUninitialize();
    if(owner==mainWnd&&al&&al->w==session){
        if(hr==S_OK){
            al->copied=batch->n;
            if(!SetTimer(owner,AL_COPY_NOTICE,3500,NULL))al->copied=0;
            alRedraw();
        }else if(hr!=HRESULT_FROM_WIN32(ERROR_CANCELLED))report(owner,gw(GW_INCOMPLETE));
    }
    alRelease(session);free(batch);alPickingDestination=FALSE;
}
