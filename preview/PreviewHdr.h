#pragma once
// Use the capture engine's display enumeration. Never modify the classic
// editor's current selection or overwrite an uncommitted classic preference.
static int pvDisplays(HdrMonitor *out){
#ifdef PREVIEW_TEST
    if(pvIsTest){
        out[0]=(HdrMonitor){0x123456789ABCDEF0ULL,L"1  ·  Studio 27",H_HDR,FALSE,L""};
        out[1]=(HdrMonitor){0x789ABCDEF0123456ULL,L"2  ·  Office 24",H_SDR,FALSE,L""};
        for(int i=0;i<2;i++){
            DISPLAY_DEVICEW d={.cb=sizeof(d)};
            if(EnumDisplayDevicesW(NULL,i,&d,0))StringCchCopyW(out[i].source,CCHDEVICENAME,d.DeviceName);
        }
        return 2;
    }
#endif
    BYTE saved[sizeof(hdrPage)];
    CopyMemory(saved,&hdrPage,sizeof(hdrPage));hdrDetect();
    int count=hdrPage.n;
    CopyMemory(out,hdrPage.screens,count*sizeof(*out));
    CopyMemory(&hdrPage,saved,sizeof(hdrPage));
    return count;
}
static void pvHdr(PVRequest *cmd){
    HdrMonitor monitors[24]={0};
    int count=pvDisplays(monitors);
    BOOL ok=cmd->a==-1;
    if(!ok&&!mainWnd&&(unsigned)cmd->a<=HDR_INHERIT&&wcslen(cmd->text)==16&&wcsspn(cmd->text,L"0123456789ABCDEF")==16){
        ULONGLONG id=wcstoull(cmd->text,NULL,16);
        int matched=0;
        for(int i=0;i<count;i++)if(monitors[i].key==id&&!monitors[i].clone)matched++;
        if(id&&matched==1&&(cfg.v[HDR]||cmd->a==HDR_INHERIT)){
            Settings next=cfg;
            if(hdrSetRule(&next.hdr,id,cmd->a)&&storePrefs(&next)){
                cfg=next;ok=TRUE;if(!shot.busy)quitIdle();
            }
        }
    }
    WCHAR list[4096]=L"";
    for(int i=0;i<count;i++){
        HdrMonitor screen=monitors[i];
        for(int j=0;j<count;j++)if(j!=i&&monitors[j].key==screen.key)screen.clone=TRUE;
        for(WCHAR *c=screen.label;*c;c++)if(*c<32)*c=' ';
        int state=screen.status==H_HDR?2:screen.status==H_SDR?1:screen.status==H_ADV?3:0;
        WCHAR line[132];
        StringCchPrintfW(line,ARRAYSIZE(line),L"%016llX\t%d\t%d\t%d\t%.63ls\t%.31ls\n",screen.key,
            state,!!screen.clone,hdrRule(&cfg.hdr,screen.key),screen.label,screen.source);
        StringCchCatW(list,ARRAYSIZE(list),line);
    }
    pvEmit(PV_HDR_RESULT,ok,cfg.hdr.count,list);
}
