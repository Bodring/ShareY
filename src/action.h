// Include after settings.h. Keep WinMM out of the resident process until first use.
static BOOL liteSoundPath(BOOL capture,WCHAR path[MAX_PATH]){
    if(!cfg.v[capture?CAPTURE_SOUND:ACTION_SOUND])return FALSE;
    DWORD length=GetModuleFileNameW(NULL,path,MAX_PATH);
    LPCWSTR suffix=capture?L"\\engine\\sounds\\CaptureSound.wav":L"\\engine\\sounds\\ActionCompletedSound.wav";
    return length&&length<MAX_PATH&&PathRemoveFileSpecW(path)&&
        SUCCEEDED(StringCchCatW(path,MAX_PATH,suffix))&&fileExists(path);
}
static void playLiteSound(BOOL capture){
    WCHAR path[MAX_PATH];
    if(testing||!liteSoundPath(capture,path))return;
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
    playLiteSound(FALSE);
}
static void playCaptureSound(void){
    playLiteSound(TRUE);
}
