#pragma once
// The six commands use independent Win32 registrations. There is no keyboard hook.
#define KEY_COUNT 6
#define KEY_ID 20
static const UINT keyCommand[KEY_COUNT]={109,110,111,112,113,103};
#define keyName ((LPCWSTR[]){    T(13),T(14),T(15),T(16),T(17),T(18)})
_Static_assert(BIND_PICK==BIND_REGION+KEY_COUNT-1,"Binding preferences must stay contiguous");
static int boundKeys[KEY_COUNT];
static unsigned keyFakeBlocked;
static BOOL keyModifier(UINT vk){
    return vk==VK_SHIFT||vk==VK_CONTROL||vk==VK_MENU||vk==VK_LWIN||vk==VK_RWIN||
        (vk>=VK_LSHIFT&&vk<=VK_RMENU);
}
static BOOL keyValid(int value){
    UINT vk=value&255,mods=(value>>8)&15;
    if(vk<8||vk>254||keyModifier(vk)||vk==VK_ESCAPE||vk==VK_TAB||vk==VK_BACK||
       vk==VK_CAPITAL||vk==VK_SCROLL||vk==VK_NUMLOCK||vk==VK_F12||
       (vk==VK_F4&&(mods&MOD_ALT)))return FALSE;
    return vk==VK_SNAPSHOT||(vk>=VK_F1&&vk<=VK_F24)||(mods&(MOD_CONTROL|MOD_ALT|MOD_WIN));
}
static int keyDuplicate(const Settings *s,int index,int value){
    for(int i=0;value&&i<KEY_COUNT;i++)if(i!=index&&s->v[BIND_REGION+i]==value)return i;
    return -1;
}
static void keyDescription(int value,WCHAR *dest,size_t n){
    UINT vk=value&255,mods=(value>>8)&15;
    WCHAR key[48]={0};
    if(!value)StringCchCopyW(key,ARRAYSIZE(key),T(19));
    else if(vk==VK_SNAPSHOT)StringCchCopyW(key,ARRAYSIZE(key),L"Print Screen");
    else if((vk>='A'&&vk<='Z')||(vk>='0'&&vk<='9'))key[0]=(WCHAR)vk;
    else if(vk>=VK_F1&&vk<=VK_F24)StringCchPrintfW(key,ARRAYSIZE(key),L"F%u",vk-VK_F1+1);
    else{
        UINT code=MapVirtualKeyW(vk,MAPVK_VK_TO_VSC_EX);
        LONG param=(LONG)(((code&255)<<16)|((code&0xff00)?(1u<<24):0));
        if(!GetKeyNameTextW(param,key,ARRAYSIZE(key)))StringCchPrintfW(key,ARRAYSIZE(key),L"VK %02X",vk);
    }
    StringCchPrintfW(dest,n,L"%s%s%s%s%s",(mods&MOD_CONTROL)?L"Ctrl + ":L"",
        (mods&MOD_ALT)?L"Alt + ":L"",(mods&MOD_SHIFT)?L"Shift + ":L"",
        (mods&MOD_WIN)?L"Win + ":L"",key);
}
static void releaseKey(int i){
    if(boundKeys[i]&&!testing)UnregisterHotKey(trayWnd,KEY_ID+i);
    boundKeys[i]=0;
}
static void releaseKeys(void){
    for(int i=0;i<KEY_COUNT;i++)releaseKey(i);
}
static void syncKeys(void){
    // Release only changed assignments first, so swapping two bindings is possible.
    for(int i=0;i<KEY_COUNT;i++){
        if(!cfg.v[KEYS]||boundKeys[i]!=cfg.v[BIND_REGION+i])releaseKey(i);
    }
    if(!cfg.v[KEYS])return;
    for(int i=0;i<KEY_COUNT;i++){
        int value=cfg.v[BIND_REGION+i];
        if(boundKeys[i]||!keyValid(value))continue;
        BOOL ok;
        if(testing){
            ok=!(keyFakeBlocked&(1u<<i));
            for(int j=0;j<KEY_COUNT;j++)if(boundKeys[j]==value)ok=FALSE;
        }else ok=RegisterHotKey(trayWnd,KEY_ID+i,((UINT)value>>8)|MOD_NOREPEAT,value&255);
        if(ok)boundKeys[i]=value;
    }
}
static unsigned keyConflicts(void){
    unsigned mask=0;
    if(cfg.v[KEYS])for(int i=0;i<KEY_COUNT;i++)
        if(cfg.v[BIND_REGION+i]&&!boundKeys[i])mask|=1u<<i;
    return mask;
}
static UINT keyCommandFromEvent(WPARAM id,LPARAM data){
    if(!cfg.v[KEYS]||id<KEY_ID||id>=KEY_ID+KEY_COUNT)return 0;
    int i=(int)id-KEY_ID;
    if(!boundKeys[i]||boundKeys[i]!=KEY_COMBO(HIWORD(data),LOWORD(data)))return 0;
    return keyCommand[i];
}
static BOOL keySelfTest(void){
    if(!testing)return FALSE;
    Settings before=cfg;
    unsigned savedBlocked=keyFakeBlocked;
    BOOL ok=TRUE;
    releaseKeys();cfg.v[KEYS]=1;
    for(int i=0;i<KEY_COUNT;i++)cfg.v[BIND_REGION+i]=meta[BIND_REGION+i].def;
    keyFakeBlocked=1u<<1;
    syncKeys();
    if(keyConflicts()!=(1u<<1)||boundKeys[1])ok=FALSE;
    for(int i=0;i<KEY_COUNT;i++){
        int value=cfg.v[BIND_REGION+i];
        if(keyCommandFromEvent(KEY_ID+i,MAKELPARAM(value>>8,value&255))!=(i==1?0:keyCommand[i]))ok=FALSE;
    }
    keyFakeBlocked=0;syncKeys();
    if(keyConflicts()||keyCommandFromEvent(KEY_ID+1,MAKELPARAM(0,VK_SNAPSHOT))!=110)ok=FALSE;
    cfg.v[BIND_REGION]=KEY_COMBO('J',MOD_CONTROL|MOD_SHIFT);syncKeys();
    if(keyCommandFromEvent(KEY_ID,MAKELPARAM(MOD_CONTROL|MOD_SHIFT,'J'))!=109||
       keyCommandFromEvent(KEY_ID,MAKELPARAM(MOD_CONTROL,VK_SNAPSHOT)))ok=FALSE;
    if(keyDuplicate(&cfg,1,cfg.v[BIND_REGION])!=0||keyValid('X')||keyValid(KEY_COMBO(VK_F12,MOD_CONTROL)))ok=FALSE;
    cfg.v[BIND_MONITOR]=0;syncKeys();
    if(boundKeys[1]||keyConflicts())ok=FALSE;
    cfg.v[KEYS]=0;syncKeys();
    for(int i=0;i<KEY_COUNT;i++)if(boundKeys[i])ok=FALSE;
    cfg=before;keyFakeBlocked=savedBlocked;syncKeys();
    return ok;
}

