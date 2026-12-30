#pragma once
// Keep unrelated sessions, file mappings and pipe endpoints out of child
// processes. The values in a capture Session must stay identical in the child.
static BOOL startCaptureProcess(LPCWSTR exe,LPWSTR args,DWORD flags,STARTUPINFOW startup,
                                HANDLE *handles,size_t count,PROCESS_INFORMATION *process){
    size_t used=0;
    for(size_t i=0;i<count;i++)if(handles[i])handles[used++]=handles[i];
    if(!used)return FALSE;
    STARTUPINFOEXW info={0};
    info.StartupInfo=startup;info.StartupInfo.cb=sizeof(info);
    SIZE_T bytes=0;
    InitializeProcThreadAttributeList(NULL,1,0,&bytes);
    if(!bytes)return FALSE;
    info.lpAttributeList=HeapAlloc(GetProcessHeap(),0,bytes);
    if(!info.lpAttributeList)return FALSE;
    BOOL ok=FALSE;
    if(InitializeProcThreadAttributeList(info.lpAttributeList,1,0,&bytes)){
        ok=UpdateProcThreadAttribute(info.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
              handles,used*sizeof(*handles),NULL,NULL)&&
           CreateProcessW(exe,args,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|flags,
              NULL,NULL,&info.StartupInfo,process);
        DeleteProcThreadAttributeList(info.lpAttributeList);
    }
    HeapFree(GetProcessHeap(),0,info.lpAttributeList);
    return ok;
}
