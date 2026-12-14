#pragma once
// One outstanding request per worker. File path strings survive a month
// reallocation. The gallery owns them until both queues have been closed.
enum { AL_LOOKUP=6865, AL_CONVERT=6866 };
typedef struct { int limit; WCHAR path[MAX_PATH],value[MAX_PATH]; } AlRequest;
_Static_assert(sizeof(AlRequest)==1044,"GalleryJob.cs packet size");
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
static BOOL alStartJob(AlJob *j){
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    STARTUPINFOEXW si={.StartupInfo.cb=sizeof(si)};
    PROCESS_INFORMATION pi={0};
    HANDLE child[2]={0};SIZE_T size=0;BOOL ok=FALSE;
    WCHAR args[MAX_PATH+128];
    if(!CreatePipe(child,&j->send,&sa,4096)||!CreatePipe(&j->receive,child+1,&sa,4096)||
       !SetHandleInformation(j->send,HANDLE_FLAG_INHERIT,0)||!SetHandleInformation(j->receive,HANDLE_FLAG_INHERIT,0)||
       FAILED(StringCchPrintfW(args,ARRAYSIZE(args),L"\"%s\" --gallery-job %llu %llu %s",
        engine,(ULONGLONG)child[0],(ULONGLONG)child[1],languageTags[currentLanguage])))goto done;
    InitializeProcThreadAttributeList(NULL,1,0,&size);
    si.lpAttributeList=malloc(size);
    if(si.lpAttributeList&&InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)){
        if(UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,child,sizeof(child),NULL,NULL)&&
           CreateProcessW(engine,args,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,NULL,NULL,&si.StartupInfo,&pi)){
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
static BOOL alEnqueue(AlJob *j,WCHAR *path){
    if(j->count==j->cap){
        int cap=j->cap?j->cap*2:32;
        WCHAR **paths=realloc(j->paths,sizeof(*paths)*cap);
        if(!paths)return FALSE;
        j->paths=paths;j->cap=cap;
    }
    if(j->count==j->done&&!SetTimer(mainWnd,j->limit?AL_CONVERT:AL_LOOKUP,j->limit?20:300,NULL))return FALSE;
    j->paths[j->count++]=path;
    return TRUE;
}
static void alJobTick(UINT id){
    if(!al)return;
    AlJob *j=id==AL_LOOKUP?&al->lookup:&al->copies;
    if(j->done>=j->count)return;
    DWORD n=0;
    if(j->busy){
        BYTE result;
        if(!PeekNamedPipe(j->receive,NULL,0,NULL,&n,NULL))goto failed;
        if(!n){
            if(WaitForSingleObject(j->process,0)!=WAIT_TIMEOUT||GetTickCount64()-j->started>60000)goto failed;
            return;
        }
        if(!ReadFile(j->receive,&result,1,&n,NULL)||n!=1)goto failed;
        if(result==2)j->errors++;
        else if(result==1&&!j->limit){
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
            if(!j->process&&!alStartJob(j))goto failed;
            StringCchCopyW(msg.path,MAX_PATH,path);
            StringCchCopyW(msg.value,MAX_PATH,j->limit?j->folder:al->query);
            if(!WriteFile(j->send,&msg,sizeof(msg),&n,NULL)||n!=sizeof(msg))goto failed;
            j->busy=TRUE;j->started=GetTickCount64();SetTimer(mainWnd,id,25,NULL);return;
        }
    }
    goto finish;
failed:
    j->errors+=j->count-j->done;j->done=j->count;j->busy=FALSE;
finish:
    KillTimer(mainWnd,id);alShutdownJob(j);alRedraw();
}
