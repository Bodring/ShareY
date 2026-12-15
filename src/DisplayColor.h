#pragma once
// Same display identity and status for the settings page and the capture DLL.
static inline ULONGLONG hdrDisplayHash(LPCWSTR path){
    if(!*path)return 0;
    ULONGLONG hash=14695981039346656037ULL;
    for(int i=0;i<128&&path[i];i++)hash=(hash^path[i])*1099511628211ULL;
    return hash;
}
enum DisplayColor { ColorUnknown,ColorSDR,ColorHDR,ColorAdvanced };
static inline enum DisplayColor displayColor(DISPLAYCONFIG_PATH_TARGET_INFO target){
    // The newer request has an explicit active color mode (SDR / WCG / HDR).
    struct {DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO color;DWORD active;} v2;
    ZeroMemory(&v2,sizeof(v2));
    DISPLAYCONFIG_DEVICE_INFO_HEADER header={(DISPLAYCONFIG_DEVICE_INFO_TYPE)15,sizeof(v2),target.adapterId,target.id};
    v2.color.header=header;
    if(!DisplayConfigGetDeviceInfo(&v2.color.header))
        return v2.active==2?ColorHDR:v2.active<2?ColorSDR:ColorUnknown;
    DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO v1;
    ZeroMemory(&v1,sizeof(v1));
    v1.header=header;
    v1.header.type=DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO;
    v1.header.size=sizeof(v1);
    if(DisplayConfigGetDeviceInfo(&v1.header))return ColorUnknown;
    return v1.advancedColorEnabled?ColorAdvanced:ColorSDR;
}
