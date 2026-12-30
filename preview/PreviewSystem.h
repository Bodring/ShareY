#pragma once

static void pvSystemInfo(PVRequest *cmd){
    GeneralEntry entry={0};
    if(!generalPath[0]){
        DWORD n=GetModuleFileNameW(NULL,generalPath,MAX_PATH);
        if(!n||n>=MAX_PATH)generalPath[0]=0;
    }
    // Native QA uses the same parser and compare-before-write routines with
    // the in-memory Run entry from the classic settings tests.
#ifdef PREVIEW_TEST
    BOOL prev=testing;
    if(pvIsTest){
        testing=TRUE;
        if(cmd->op==PV_SYSTEM&&cmd->a==1){
            generalTest.type=REG_SZ;
            StringCchCopyW(generalTest.command,MAX_PATH,L"\"C:\\Preview 2\\ShareY Preview.exe\" --tray");
        }
    }
#else
    if(pvIsTest)return;
#endif
    entry=generalRead(NULL);
    if(cmd->op==PV_STARTUP){
        BOOL move=cmd->text[0]!=0;
        BOOL permitted=!mainWnd&&generalPath[0]&&(unsigned)cmd->a<=1&&(unsigned)cmd->b<=1&&
            (move?(cmd->a&&entry.status==START_OTHER&&!lstrcmpW(entry.exe,cmd->text)):
                   (entry.status==START_CURRENT||(cmd->a&&entry.status==START_OFF)));
        if(permitted){
            generalCurrent=entry;
            if(generalWrite(!!cmd->a,!!cmd->b,move)!=ERROR_SUCCESS)permitted=FALSE;
            entry=generalRead(NULL);
        }
        if(!permitted)pvError(L"Не удалось обновить автозапуск Preview. Проверьте текущую привязку.");
    }
    WCHAR buf[768],command[MAX_PATH];
    if(entry.status!=START_CURRENT&&!generalCommand(command,TRUE))entry.status=START_LONG;
    StringCchPrintfW(buf,ARRAYSIZE(buf),L"%s\n%llu,%llu,%llu,%llu,%llu",
        entry.status==START_OTHER?entry.exe:L"",recentTimes.frame,recentTimes.clipboard,
        recentTimes.png,recentTimes.preview,recentTimes.saved);
#ifdef PREVIEW_TEST
    testing=prev;
#endif
    if(cmd->op==PV_STARTUP&&!pvIsTest)pvConfig(0);
    pvEmit(PV_SYSTEM_RESULT,entry.status,entry.window,buf);
}

static int pvImportFields[SY_INI_COUNT];
static BOOL pvImportReady;
static void pvTransfer(PVRequest *cmd){
    BOOL prepared=pvImportReady;
    pvImportReady=FALSE;
    if(mainWnd){pvEmit(PV_TRANSFER_RESULT,cmd->a,0,L"Настройки сейчас заняты. Повторите позже.");return;}
    if(cmd->a==0){
        BarPrefs bar;barRead(&bar);
        char bytes[SY_INI_BUFFER];
        WCHAR out[SY_INI_BUFFER]={0};
        int n=encodeSettings(&cfg,&bar,bytes,sizeof(bytes));
        if(n>0&&n<SY_INI_BUFFER&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes,n,out,ARRAYSIZE(out)-1)){
            pvEmit(PV_TRANSFER_RESULT,0,1,out);return;
        }
    }else if(cmd->a==1){
        // Input is the bounded UTF-8 numeric subset assembled in the shell.
        char bytes[8192];
        int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,cmd->text,-1,bytes,sizeof(bytes),NULL,NULL);
        if(n>1&&decodeSettings((BYTE*)bytes,n-1,pvImportFields)){
            pvImportFields[KEYS]=SY_INI_MISSING;
            int count=0;WCHAR keys[2048]=L"";
            for(int i=0;i<SY_INI_COUNT;i++)if(pvImportFields[i]!=SY_INI_MISSING){
                if(count++)StringCchCatW(keys,ARRAYSIZE(keys),L",");
                StringCchCatW(keys,ARRAYSIZE(keys),syIniName(i));
            }
            if(count){
                pvImportReady=TRUE;pvEmit(PV_TRANSFER_RESULT,1,count,keys);return;
            }
        }
    }else if(cmd->a==2&&prepared){
        int save=pvImportFields[SAVE],copy=pvImportFields[COPY];
        if(((save==SY_INI_MISSING?cfg.v[SAVE]:save)||(copy==SY_INI_MISSING?cfg.v[COPY]:copy))&&
           importSettings(NULL,pvImportFields)){
            syncAfterActions();alScheduleExpiry();if(!shot.busy)quitIdle();
            pvConfig(0);pvEmit(PV_TRANSFER_RESULT,2,1,L"");return;
        }
    }
    pvEmit(PV_TRANSFER_RESULT,cmd->a,0,cmd->a==1?L"Не удалось прочитать настройки. Проверьте секцию [Lite] и значения.":L"Не удалось записать параметры.");
}
