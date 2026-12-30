// This entry point is called only by the playback child. No MF DLL is
// imported by the main process or by a cold launch into the tray.
#define _WIN32_WINNT 0x0A00
#define COBJMACROS
#include <windows.h>
#include <mfplay.h>

typedef HRESULT (WINAPI *CreatePlayer)(LPCWSTR,BOOL,MFP_CREATION_OPTIONS,IMFPMediaPlayerCallback*,HWND,IMFPMediaPlayer**);
static const GUID positionUnits={0};
__declspec(dllexport) IMFPMediaPlayer * WINAPI PV_StartPlayer(const WCHAR *path,HWND target,BOOL mute){
    if(!path||!IsWindow(target))return NULL;
    HMODULE module=LoadLibraryExW(L"mfplay.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!module)return NULL;
    CreatePlayer create=(CreatePlayer)(void*)GetProcAddress(module,"MFPCreateMediaPlayer");
    IMFPMediaPlayer *player=NULL;
    if(!create||FAILED(create(path,FALSE,MFP_OPTION_NONE,NULL,target,&player))||!player)return NULL;
    IMFPMediaPlayer_SetBorderColor(player,RGB(13,14,20));
    if(mute)IMFPMediaPlayer_SetMute(player,TRUE);
    return player;
}
__declspec(dllexport) LONGLONG WINAPI PV_Player(IMFPMediaPlayer *player,int operation,LONGLONG value){
    if(!player)return -1;
    PROPVARIANT v={0};MFP_MEDIAPLAYER_STATE state=MFP_MEDIAPLAYER_STATE_EMPTY;
    HRESULT hr=E_INVALIDARG;
    switch(operation){
    case 1:hr=IMFPMediaPlayer_Play(player);break;
    case 2:hr=IMFPMediaPlayer_Pause(player);break;
    case 3:hr=IMFPMediaPlayer_UpdateVideo(player);break;
    case 4:hr=IMFPMediaPlayer_SetMute(player,value!=0);break;
    case 5:
        if(value<0||value>604800000)return -1;
        v.vt=VT_I8;v.hVal.QuadPart=value*10000;
        hr=IMFPMediaPlayer_SetPosition(player,&positionUnits,&v);
        break;
    case 6:
    case 7:
        hr=operation==6?IMFPMediaPlayer_GetPosition(player,&positionUnits,&v):
                         IMFPMediaPlayer_GetDuration(player,&positionUnits,&v);
        if(SUCCEEDED(hr)&&(v.vt==VT_I8||v.vt==VT_UI8))return v.hVal.QuadPart/10000;
        PropVariantClear(&v);return -1;
    case 8:
        if(SUCCEEDED(IMFPMediaPlayer_GetState(player,&state)))return state;
        return -1;
    case 9:
        IMFPMediaPlayer_Shutdown(player);IMFPMediaPlayer_Release(player);return 0;
    default:return -1;
    }
    return SUCCEEDED(hr)?0:-1;
}
