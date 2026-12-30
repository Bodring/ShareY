#pragma once
// Keep the viewer independent of a refresh, a changed filter or a new
// capture. The frozen order is sent once in a read-only mapping.
#include "OcrWords.h"
enum { AL_VIEW_POLL=6887 };
static struct { HANDLE process; ULONGLONG started; DWORD mode; } alImageJob;
#ifdef GALLERY_CHECK
static struct { int requests; DWORD mode,index,count; WCHAR first[MAX_PATH],second[MAX_PATH]; } alLastView;
#endif
static void alPollImage(BOOL closing){
    if(!alImageJob.process)return;
    DWORD code=VIEW_FAILED;
    if(WaitForSingleObject(alImageJob.process,0)==WAIT_TIMEOUT){
        if(!closing&&GetTickCount64()-alImageJob.started<60000)return;
        TerminateProcess(alImageJob.process,VIEW_FAILED);
    }else if(!GetExitCodeProcess(alImageJob.process,&code))code=VIEW_FAILED;
    CloseHandle(alImageJob.process);alImageJob.process=NULL;KillTimer(trayWnd,AL_VIEW_POLL);
    if(closing)return;
    if(!code){
        if(alImageJob.mode!=VIEW_EDIT)feedback(gl(GL_COPIED),NULL,-1,FALSE);
        return;
    }
    LPCWSTR error=gl(code==VIEW_LIMIT?GL_LIMIT:code==VIEW_BUSY?GL_COPY_FAIL:GL_UNAVAILABLE);
    if(code==VIEW_CHANGED)error=ocrLabel(currentLanguage,OCR_CHANGED);
    feedback(error,NULL,-1,TRUE);
}
static AlBatch *alViewSnapshot(AlFile *f,DWORD *index){
    // A single selected item can also be in a month outside the current
    // virtual window. In that case preview just that item.
    if(alIndex(f)<0)return alSelectionSnapshot(f);
    int count=0;size_t chars=0;
    for(int i=0;i<al->n;i++){
        AlFile *item=al->cells[i].file;if(item->kind!=1)continue;
        if(item==f)*index=count;
        chars+=wcslen(item->path)+1;count++;
        if(chars>VIEW_MAX_BYTES/sizeof(WCHAR))return NULL;
    }
    AlBatch *batch=calloc(1,sizeof(AlBatch)+count*sizeof(WCHAR*)+chars*sizeof(WCHAR));
    if(!batch)return NULL;
    WCHAR *out=(WCHAR*)(batch->path+count);batch->chars=chars;
    for(int i=0;i<al->n;i++){
        AlFile *item=al->cells[i].file;if(item->kind!=1)continue;
        size_t len=wcslen(item->path)+1;batch->path[batch->n++]=out;
        memcpy(out,item->path,len*sizeof(WCHAR));out+=len;
    }
    return batch;
}
static BOOL alViewSend(AlBatch *batch,DWORD index,DWORD mode){
    if(!batch||index>=(DWORD)batch->n||!batch->chars||batch->chars>VIEW_MAX_BYTES/sizeof(WCHAR))return FALSE;
    if(!alSafeFile(batch->path[index])||alKind(batch->path[index])!=1)return FALSE;
    if(mode==VIEW_COMPARE&&(batch->n!=2||!alSafeFile(batch->path[1])||alKind(batch->path[1])!=1))return FALSE;
    if(testing){
#ifdef GALLERY_CHECK
        alLastView.requests++;alLastView.index=index;alLastView.count=batch->n;alLastView.mode=mode;
        wcscpy(alLastView.first,batch->path[index]);
        wcscpy(alLastView.second,batch->n>1?batch->path[1]:L"");
#endif
        return TRUE;
    }
    BOOL visible=mode==VIEW_COMPARE||mode==VIEW_LIGHTBOX||mode==VIEW_PIN;
    if(!visible&&alImageJob.process){feedback(gl(GL_BUSY),NULL,-1,TRUE);return TRUE;}
    ViewerRequest req={.bytes=(DWORD)(batch->chars*sizeof(WCHAR)),.count=batch->n,.index=index,.mode=mode,
        .style={.language=currentLanguage,.sequence=GetClipboardSequenceNumber(),.background=ui.bg,.foreground=ui.fg,
            .field=ui.fill,.accent=ui.activePage,.onAccent=ui.onAccent}};
    GetWindowRect(mainWnd,&req.host);
    LOGFONTW font={0};
    if(GetObjectW(ui.body,sizeof(font),&font))StringCchCopyW(req.face,LF_FACESIZE,font.lfFaceName);
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,req.bytes,NULL);
    if(!map)return FALSE;
    void *dst=MapViewOfFile(map,FILE_MAP_WRITE,0,0,req.bytes);
    if(!dst){CloseHandle(map);return FALSE;}
    CopyMemory(dst,batch->path[0],req.bytes);UnmapViewOfFile(dst);
    AlJob job={0};DWORD n=0;
    BOOL ok=alStartJob(&job,L"--view")&&DuplicateHandle(GetCurrentProcess(),map,job.process,&req.paths,FILE_MAP_READ,FALSE,0);
    CloseHandle(map);
    if(ok&&(visible||mode==VIEW_EDIT))AllowSetForegroundWindow(GetProcessId(job.process));
    if(ok&&!visible)ok=SetTimer(trayWnd,AL_VIEW_POLL,55,NULL)!=0;
    if(ok)ok=WriteFile(job.send,&req,sizeof(req),&n,NULL)&&n==sizeof(req);
    if(ok){
        if(visible)CloseHandle(job.process);
        else{alImageJob.process=job.process;alImageJob.started=GetTickCount64();alImageJob.mode=mode;}
        job.process=NULL;
    }else if(!visible)KillTimer(trayWnd,AL_VIEW_POLL);
    alShutdownJob(&job);return ok;
}
static void alShowImage(AlFile *f,DWORD mode){
    if(!al||al->selecting)return;
    DWORD index=0;AlBatch *batch=NULL;
    if(mode==VIEW_COMPARE){
        if(!alPair())return;
        batch=alSelectionSnapshot(NULL);
    }else{
        if(!f||f->kind!=1)return;
        batch=mode==VIEW_LIGHTBOX?alViewSnapshot(f,&index):alSelectionSnapshot(f);
    }
    BOOL ok=alViewSend(batch,index,mode);free(batch);
    if(!ok&&!testing)feedback(gl(GL_UNAVAILABLE),NULL,-1,TRUE);
}
static AlFile *alSingle(void){
    BOOL starred;
    return al->selected?al->selected==1?alSelectedFile(&starred):NULL:al->focus;
}
static void alPreview(AlFile *f){
    if(!f)return;
    if(f->kind==1)alShowImage(f,VIEW_LIGHTBOX);
    else alOpen(f,FALSE);
}
static void alActivateSelection(void){
    if(al->selecting)return;
    if(alPair())alShowImage(NULL,VIEW_COMPARE);
    else alPreview(alSingle());
}
