#pragma once
static BOOL startImageProcess(LPCWSTR worker,LPCWSTR mode,LPCWSTR language,HANDLE *process,HANDLE *send,HANDLE *receive){
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    STARTUPINFOEXW si;ZeroMemory(&si,sizeof(si));si.StartupInfo.cb=sizeof(si);
    PROCESS_INFORMATION pi;ZeroMemory(&pi,sizeof(pi));
    HANDLE child[2]={0};SIZE_T size=0;BOOL ok=FALSE;
    WCHAR args[MAX_PATH+128];
    if(!CreatePipe(child,send,&sa,4096)||!CreatePipe(receive,child+1,&sa,4096)||
       !SetHandleInformation(*send,HANDLE_FLAG_INHERIT,0)||!SetHandleInformation(*receive,HANDLE_FLAG_INHERIT,0)||
       FAILED(StringCchPrintfW(args,ARRAYSIZE(args),L"\"%s\" %s %llu %llu %s",
        worker,mode,(ULONGLONG)child[0],(ULONGLONG)child[1],language)))goto done;
    InitializeProcThreadAttributeList(NULL,1,0,&size);
    si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)malloc(size);
    if(si.lpAttributeList&&InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)){
        if(UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,child,sizeof(child),NULL,NULL)&&
           CreateProcessW(worker,args,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,NULL,NULL,&si.StartupInfo,&pi)){
            *process=pi.hProcess;CloseHandle(pi.hThread);ok=TRUE;
        }
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    free(si.lpAttributeList);
done:
    for(int i=0;i<2;i++)if(child[i])CloseHandle(child[i]);
    if(!ok){if(*send)CloseHandle(*send);if(*receive)CloseHandle(*receive);*send=*receive=NULL;}
    return ok;
}
