#pragma once
// One outstanding request per worker. File path strings survive a month
// reallocation. The gallery owns them until both queues have been closed.
enum { AL_LOOKUP=6865, AL_CONVERT=6866 };
#include "GalleryProtocol.h"
_Static_assert(sizeof(AlRequest)==1044,"GalleryWorker packet size");
static void alShutdownJob(AlJob *j){
    if(j->send)CloseHandle(j->send);
    if(j->receive)CloseHandle(j->receive);
    if(j->process){
        // Recognition is read-only. Let an active encoder finish its current
        // atomic copy and exit at EOF so no partial file is left behind.
        if(!j->limit&&WaitForSingleObject(j->process,0)==WAIT_TIMEOUT){
            TerminateProcess(j->process,0);WaitForSingleObject(j->process,1000);
        }
        CloseHandle(j->process);
    }
    j->send=j->receive=j->process=NULL;
}
static void alCancelJob(AlJob *j){
    KillTimer(mainWnd,j==&al->copies?AL_CONVERT:AL_LOOKUP);
    alShutdownJob(j);free(j->paths);*j=(AlJob){0};
}
static BOOL alStartJob(AlJob *j,LPCWSTR mode){
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    STARTUPINFOEXW si={.StartupInfo.cb=sizeof(si)};
    PROCESS_INFORMATION pi={0};
    HANDLE child[2]={0};SIZE_T size=0;BOOL ok=FALSE;
    WCHAR args[MAX_PATH+128],worker[MAX_PATH];
    if(FAILED(StringCchCopyW(worker,MAX_PATH,engine))||!PathRemoveFileSpecW(worker)||
       !PathAppendW(worker,L"GalleryWorker.exe"))return FALSE;
    if(!CreatePipe(child,&j->send,&sa,4096)||!CreatePipe(&j->receive,child+1,&sa,4096)||
       !SetHandleInformation(j->send,HANDLE_FLAG_INHERIT,0)||!SetHandleInformation(j->receive,HANDLE_FLAG_INHERIT,0)||
       FAILED(StringCchPrintfW(args,ARRAYSIZE(args),L"\"%s\" %s %llu %llu %s",
        worker,mode,(ULONGLONG)child[0],(ULONGLONG)child[1],languageTags[currentLanguage])))goto done;
    InitializeProcThreadAttributeList(NULL,1,0,&size);
    si.lpAttributeList=malloc(size);
    if(si.lpAttributeList&&InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)){
        if(UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,child,sizeof(child),NULL,NULL)&&
           CreateProcessW(worker,args,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,NULL,NULL,&si.StartupInfo,&pi)){
            j->process=pi.hProcess;CloseHandle(pi.hThread);ok=TRUE;
        }
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    free(si.lpAttributeList);
done:
    for(int i=0;i<2;i++)if(child[i])CloseHandle(child[i]);
    if(!ok)alShutdownJob(j);
    return ok;
}
// A one-shot request shares the private pipes. The parent owns the returned
// process handle, the worker owns the window and its asynchronous recognition.
static HANDLE alStartOcr(const OcrRequest *request,BOOL preview){
    AlJob job={0};
    if(!alStartJob(&job,preview?L"--ocr":L"--ocr-copy"))return NULL;
    DWORD n=0;
    if(!WriteFile(job.send,request,sizeof(*request),&n,NULL)||n!=sizeof(*request)){
        alShutdownJob(&job);return NULL;
    }
    HANDLE process=job.process;job.process=NULL;
    alShutdownJob(&job);
    if(preview)AllowSetForegroundWindow(GetProcessId(process));
    return process;
}
static BOOL alEnqueue(AlJob *j,WCHAR *path){
    if(j->count==j->cap){
        int cap=alCapacity(j->cap,sizeof(*j->paths));if(!cap)return FALSE;
        WCHAR **paths=realloc(j->paths,sizeof(*paths)*cap);
        if(!paths)return FALSE;
        j->paths=paths;j->cap=cap;
    }
    if(j->count==j->done&&!SetTimer(mainWnd,j->limit?AL_CONVERT:AL_LOOKUP,j->limit?20:300,NULL))return FALSE;
    j->paths[j->count++]=path;
    return TRUE;
}
static void alResetSearch(void){
    AlJob *j=&al->lookup;
    // Never hand an outstanding response to a new query.
    if(!al->searchText||j->busy||!j->process){alCancelJob(j);return;}
    free(j->paths);
    *j=(AlJob){.process=j->process,.send=j->send,.receive=j->receive};
    if(!SetTimer(mainWnd,AL_LOOKUP,60000,NULL))alShutdownJob(j);
}
static void alJobTick(UINT id){
    if(!al)return;
    AlJob *j=id==AL_LOOKUP?&al->lookup:&al->copies;
    if(j->done>=j->count){
        KillTimer(mainWnd,id);alShutdownJob(j);return;
    }
    DWORD n=0;
    if(j->busy){
        BYTE result;
        if(!PeekNamedPipe(j->receive,NULL,0,NULL,&n,NULL))goto failed;
        if(!n){
            if(WaitForSingleObject(j->process,0)!=WAIT_TIMEOUT||GetTickCount64()-j->started>60000)goto failed;
            return;
        }
        if(!ReadFile(j->receive,&result,1,&n,NULL)||n!=1)goto failed;
        if(result>=AL_ERROR)j->errors++;
        else if(result==AL_MATCH&&!j->limit){
            AlFile *f=alByPath(j->paths[j->done]);
            if(f&&f->matchVersion==al->version){f->match=TRUE;al->dirty=TRUE;}
        }
        j->done++;j->busy=FALSE;alRedraw();
    }
    if(j->done<j->count){
        AlRequest msg={.limit=j->limit};
        WCHAR *path=j->paths[j->done];
        if(!alSafeFile(path)||(j->limit&&!alSafeDir(j->folder))){
            j->errors++;j->done++;alRedraw();
            if(j->done<j->count){SetTimer(mainWnd,id,25,NULL);return;}
        }else{
            if(!j->process&&!alStartJob(j,L"--gallery-job"))goto failed;
            if(FAILED(StringCchCopyW(msg.path,MAX_PATH,path))||
               FAILED(StringCchCopyW(msg.value,MAX_PATH,j->limit?j->folder:al->query))||!alValidRequest(&msg))goto failed;
            if(!WriteFile(j->send,&msg,sizeof(msg),&n,NULL)||n!=sizeof(msg))goto failed;
            j->busy=TRUE;j->started=GetTickCount64();SetTimer(mainWnd,id,25,NULL);return;
        }
    }
    goto finish;
failed:
    j->errors+=j->count-j->done;j->done=j->count;j->busy=FALSE;alShutdownJob(j);
finish:
    KillTimer(mainWnd,id);
    if(id!=AL_LOOKUP||!j->process||!SetTimer(mainWnd,id,60000,NULL))alShutdownJob(j);
    alRedraw();
}
