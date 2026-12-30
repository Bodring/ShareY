#pragma once
static BOOL pvBarUpdate(PVRequest *cmd,BarPrefs *p){
    if((unsigned)cmd->b>1||mainWnd)return FALSE;
    if(cmd->a==2)return writeGuides(cmd->b);
    if(cmd->a!=1)return FALSE;
    BOOL seen[LB_TOOLS+1]={0};
    WCHAR *cursor=cmd->text;
    for(int i=0;i<LB_TOOLS;++i){
        WCHAR *end=NULL;
        long n=wcstol(cursor,&end,10);
        if(end==cursor||!n||n < -LB_TOOLS||n>LB_TOOLS||*end!=(i==LB_TOOLS-1?0:L','))return FALSE;
        int id=n<0?(int)-n:(int)n;
        if(seen[id])return FALSE;
        p->order[i]=id;p->on[id]=n>0;seen[id]=TRUE;
        if(*end)cursor=end+1;
    }
    p->contrast=cmd->b;
    return barRegion(p)&&barWrite(dataDir,p);
}
static void pvBar(PVRequest *cmd){
    BarPrefs prefs;barRead(&prefs);
    BOOL ok=!cmd->a||pvBarUpdate(cmd,&prefs);
    if(cmd->a)barRead(&prefs);
    WCHAR list[120]={0};
    for(int i=0;i<LB_TOOLS;i++){
        int id=prefs.order[i];WCHAR part[8];
        StringCchPrintfW(part,ARRAYSIZE(part),L"%s%d",i?L",":L"",prefs.on[id]?id:-id);
        StringCchCatW(list,ARRAYSIZE(list),part);
    }
    int flags=(prefs.contrast?1:0)|(smartGuides()?2:0)|(highContrast()?4:0);
    pvEmit(PV_BAR_RESULT,flags,ok?cmd->a:-1,list);
}
