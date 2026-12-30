#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <string>
#include <cstdio>
#include "PreviewTextScroll.h"
#define REQUIRE(x) if(!(x)){std::printf("FAIL line %d %s\n",__LINE__,#x);return 2;}
int main(){
    HWND parent=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,600,420,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    REQUIRE(parent)
    for(int dpi:{96,120,144,168,192,216,240}){
        HWND w=CreateWindowW(L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_BORDER|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,
                    0,0,500,320,parent,nullptr,GetModuleHandleW(nullptr),nullptr);
        REQUIRE(w&&!(GetWindowLongPtrW(w,GWL_STYLE)&WS_VSCROLL))
        PreviewTextScroll rail;
        rail.attach(w,RGB(240,240,240),RGB(23,25,35),RGB(100,180,240),dpi);
        HFONT font=CreateFontW(-MulDiv(15,dpi,96),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Segoe UI");
        SendMessageW(w,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        SetWindowTextW(w,L"Only one line");REQUIRE(!rail.geometry().limit)
        std::wstring text;
        for(int i=0;i<300;i++)text+=L"0123456789 Тест\r\n";
        SetWindowTextW(w,text.c_str());
        auto g=rail.geometry();
        std::printf("%d dpi first %d visible %d limit %d\n",dpi,g.first,g.page,g.limit);
        REQUIRE(g.limit>255&&g.first==0&&g.page>=4)
        REQUIRE(g.strip.right-g.thumb.right==MulDiv(6,dpi,96)&&g.thumb.top==MulDiv(12,dpi,96))
        SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(0,-60),0);REQUIRE(rail.geometry().first==0)
        SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(0,-60),0);
        UINT wheel=3;SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&wheel,0);
        REQUIRE(wheel==0||rail.geometry().first>0)
        g=rail.geometry();
        SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(g.thumb.left,g.thumb.top+1));
        SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(g.thumb.left,900));
        SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(g.thumb.left,900));
        g=rail.geometry();
        std::printf("drag first %d limit %d\n",g.first,g.limit);
        REQUIRE(g.first==g.limit&&g.strip.bottom-g.thumb.bottom==MulDiv(12,dpi,96))
        SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(g.thumb.left,1));
        REQUIRE(rail.geometry().first<g.limit)
        SendMessageW(w,EM_SETSEL,0,0);SendMessageW(w,EM_SCROLLCARET,0,0);
        SendMessageW(w,WM_KEYDOWN,VK_NEXT,0);
        REQUIRE(rail.geometry().first>0)
        SendMessageW(w,EM_SETSEL,2,25);
        DWORD l=0,r=0;SendMessageW(w,EM_GETSEL,(WPARAM)&l,(LPARAM)&r);
        REQUIRE(l==2&&r==25)
        MoveWindow(w,0,0,245,208,FALSE);REQUIRE(rail.geometry().page<g.page)
        SendMessageW(w,WM_SETTEXT,0,(LPARAM)L"Short");REQUIRE(!rail.geometry().limit)
        DestroyWindow(w);REQUIRE(rail.edit==nullptr)
        DeleteObject(font);
    }
    DestroyWindow(parent);std::puts("OK native text: DPI, wheel, drag, page, keys, resize, selection");return 0;
}
