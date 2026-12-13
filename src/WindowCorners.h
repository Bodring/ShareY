#pragma once
// Only the Windows shell knows how to request decoration from its compositor.
static int cornerPreference(BOOL enabled,BOOL maximized){return enabled&&!maximized?2:1;}
static void windowCorners(HWND w,BOOL maximized){
    if(!w||IsIconic(w)||ui.settingCorners)return;
    int pref=cornerPreference(ui.edit.roundWindow,maximized);
    if(ui.cornerPref==pref&&!ui.regionCorners)return;
    ui.settingCorners=TRUE;
    if(ui.cornerPref!=pref){
        ui.cornerPref=pref;
        ui.regionCorners=FAILED(DwmSetWindowAttribute(w,33,&pref,sizeof(pref)));
    }
    if(ui.regionCorners&&pref==2){
        RECT r;
        if(GetWindowRect(w,&r)){
            int diameter=MulDiv(16,GetDpiForWindow(w),96);
            HRGN clip=CreateRoundRectRgn(0,0,r.right-r.left+1,r.bottom-r.top+1,diameter,diameter);
            if(clip){
                if(SetWindowRgn(w,clip,TRUE))ui.ownsClip=TRUE;
                else DeleteObject(clip);
            }
        }
    }else if(ui.ownsClip&&SetWindowRgn(w,NULL,TRUE))ui.ownsClip=FALSE;
    ui.settingCorners=FALSE;
}