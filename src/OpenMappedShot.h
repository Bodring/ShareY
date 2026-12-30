#pragma once
// One inherited section, no file paths or screenshot contents on the command line.
static BOOL editMappedShot(LPCWSTR exe,HANDLE input,DWORD offset,DWORD length){
    HANDLE section=NULL;
    if(!DuplicateHandle(GetCurrentProcess(),input,GetCurrentProcess(),&section,FILE_MAP_READ,TRUE,0))return FALSE;
    STARTUPINFOEXW si;ZeroMemory(&si,sizeof(si));si.StartupInfo.cb=sizeof(si);
    PROCESS_INFORMATION pi;ZeroMemory(&pi,sizeof(pi));
    WCHAR cmd[MAX_PATH+128];SIZE_T size=0;BOOL ok=FALSE;
    InitializeProcThreadAttributeList(NULL,1,0,&size);
    si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)malloc(size);
    if(si.lpAttributeList&&InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)){
        if(exe&&*exe&&SUCCEEDED(StringCchPrintfW(cmd,ARRAYSIZE(cmd),L"\"%s\" --edit-shot %llu %lu %lu",exe,
            (UINT64)(UINT_PTR)section,offset,length))&&
            UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&section,sizeof(section),NULL,NULL)&&
            CreateProcessW(exe,cmd,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT,NULL,NULL,&si.StartupInfo,&pi)){
            AllowSetForegroundWindow(pi.dwProcessId);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);ok=TRUE;
        }
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    free(si.lpAttributeList);CloseHandle(section);return ok;
}
