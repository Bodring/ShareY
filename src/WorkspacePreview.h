#pragma once
// Obtain thumbnails on a background STA. Only paths already displayed by
// the capture page are considered. A closed page drops the job immediately.
typedef struct {
    volatile LONG refs,cancel,done;
    WCHAR paths[4][MAX_PATH];
    HBITMAP image[4];
} WorkspaceThumbnails;
static WorkspaceThumbnails *workspaceThumbs;
enum { WS_THUMB_POLL=7713 };
static void workspaceReleaseThumbs(WorkspaceThumbnails *p){
    if(InterlockedDecrement(&p->refs))return;
    for(int i=0;i<4;i++)if(p->image[i])DeleteObject(p->image[i]);
    free(p);
}
static void workspaceLeave(void){
    if(mainWnd)KillTimer(mainWnd,WS_THUMB_POLL);
    if(workspaceThumbs){
        InterlockedExchange(&workspaceThumbs->cancel,1);
        workspaceReleaseThumbs(workspaceThumbs);workspaceThumbs=NULL;
    }
}
static DWORD WINAPI workspaceLoadThumbs(void *data){
    WorkspaceThumbnails *p=data;
    HRESULT hr=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    if(SUCCEEDED(hr)){
        for(int i=0;i<4&&!InterlockedCompareExchange(&p->cancel,0,0);i++){
            if(!p->paths[i][0]||!alSafeFile(p->paths[i]))continue;
            IShellItemImageFactory *factory=NULL;
            if(SUCCEEDED(SHCreateItemFromParsingName(p->paths[i],NULL,&IID_IShellItemImageFactory,(void**)&factory))){
                int side=i?116:720;
                IShellItemImageFactory_GetImage(factory,((SIZE){side,side}),SIIGBF_THUMBNAILONLY|SIIGBF_SCALEUP,&p->image[i]);
                IShellItemImageFactory_Release(factory);
            }
        }
        CoUninitialize();
    }
    InterlockedExchange(&p->done,1);
    workspaceReleaseThumbs(p);return 0;
}
static void workspacePollThumbs(HWND w){
    if(!workspaceThumbs||InterlockedCompareExchange(&workspaceThumbs->done,0,0)){
        KillTimer(w,WS_THUMB_POLL);
        if(workspaceThumbs&&ui.tab==CAPTURE_PAGE){
            for(int i=0;i<4;i++){
                HWND item=GetDlgItem(w,i?WP_RECENT+i-1:WP_LAST);
                if(item)InvalidateRect(item,NULL,FALSE);
            }
        }
    }
}
static void workspaceRequestThumbs(void){
    if(!cfg.v[HISTORY_ON]||(!workspace.last[0]&&!workspace.files.count)){workspaceLeave();return;}
    WCHAR files[4][MAX_PATH]={0};
    StringCchCopyW(files[0],MAX_PATH,workspace.last);
    for(int i=0;i<3&&i<workspace.files.count;i++)StringCchCopyW(files[i+1],MAX_PATH,workspace.files.path[i]);
    if(workspaceThumbs&&!memcmp(files,workspaceThumbs->paths,sizeof(files)))return;
    workspaceLeave();
    WorkspaceThumbnails *p=calloc(1,sizeof(*p));if(!p)return;
    memcpy(p->paths,files,sizeof(files));p->refs=2;workspaceThumbs=p;
    HANDLE t=CreateThread(NULL,0,workspaceLoadThumbs,p,0,NULL);
    if(!t){workspaceReleaseThumbs(p);workspaceLeave();return;}
    CloseHandle(t);
    if(!SetTimer(mainWnd,WS_THUMB_POLL,60,NULL))workspaceLeave();
}
static BOOL workspaceThumbnail(HDC d,int k,int x,int y,int width,int height){
    WorkspaceThumbnails *p=workspaceThumbs;BITMAP bm;
    if(!p||!InterlockedCompareExchange(&p->done,0,0)||!p->image[k]||
        !GetObjectW(p->image[k],sizeof(bm),&bm)||bm.bmWidth<=0||bm.bmHeight<=0)return FALSE;
    int bw=u(width),bh=MulDiv(bw,bm.bmHeight,bm.bmWidth);
    if(bh>u(height)){bh=u(height);bw=MulDiv(bh,bm.bmWidth,bm.bmHeight);}
    HDC src=CreateCompatibleDC(d);if(!src)return FALSE;
    HGDIOBJ old=SelectObject(src,p->image[k]);
    int saved=SaveDC(d);SetStretchBltMode(d,HALFTONE);SetBrushOrgEx(d,0,0,NULL);
    BOOL drawn=StretchBlt(d,u(x)+(u(width)-bw)/2,u(y)+(u(height)-bh)/2,max(1,bw),max(1,bh),src,0,0,bm.bmWidth,bm.bmHeight,SRCCOPY);
    RestoreDC(d,saved);SelectObject(src,old);DeleteDC(src);return drawn;
}
