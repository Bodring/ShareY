// Include after settings.h. Keep WinMM out of the resident process until first use.
static void playLiteSound(LPCWSTR suffix){
    if(testing)return;
    WCHAR path[MAX_PATH];
    DWORD length=GetModuleFileNameW(NULL,path,ARRAYSIZE(path));
    if(!length||length>=ARRAYSIZE(path)||!PathRemoveFileSpecW(path)||
       FAILED(StringCchCatW(path,ARRAYSIZE(path),suffix))||!fileExists(path))return;
    typedef BOOL (WINAPI *PlayFn)(LPCWSTR,HMODULE,DWORD);
    static HMODULE mm;
    static PlayFn play;
    if(!mm){
        mm=LoadLibraryExW(L"winmm.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(mm)play=(PlayFn)(void*)GetProcAddress(mm,"PlaySoundW");
    }
    if(play)play(path,NULL,0x00020003u); // SND_FILENAME | SND_NODEFAULT | SND_ASYNC
}
static void playActionSound(void){
    if(cfg.v[ACTION_SOUND])playLiteSound(L"\\engine\\sounds\\ActionCompletedSound.wav");
}
static void playCaptureSound(void){
    if(cfg.v[CAPTURE_SOUND])playLiteSound(L"\\engine\\sounds\\CaptureSound.wav");
}
