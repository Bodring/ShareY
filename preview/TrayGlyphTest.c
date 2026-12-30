#define UNICODE
#include <windows.h>
#include <stdio.h>
#include <assert.h>
static HBITMAP icons[16],original[16];
static HINSTANCE inst;
#include "legacy.inc"
#include "PreviewGlyphs.h"

static DWORD count(void){ GdiFlush(); return GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS); }
int main(void){
    inst=GetModuleHandleW(NULL);
    assert(!pvLegacyIcon(1));
    // Initialize GDI before taking the baseline.
    HBITMAP b=CreateBitmap(8,8,1,1,NULL);assert(b && DeleteObject(b));
    DWORD start=count();
    assert(eager());
    DWORD old=count();
    assert(loadIcons());
    DWORD now=count();
    printf("GDI bitmaps at startup old=%lu new=%lu\n",old-start,now-old);
    assert(old-start==16 && now==old && !pvLegacyIcon(16) && !pvLegacyIcon(-1));
    for(unsigned i=0;i<16;i++){
        HBITMAP bmp=pvLegacyIcon(i);
        assert(bmp&&bmp==pvLegacyIcon(i));
        DIBSECTION a={0},b={0};
        assert(GetObjectW(bmp,sizeof(a),&a)==sizeof(a));
        assert(GetObjectW(original[i],sizeof(b),&b)==sizeof(b));
        assert(a.dsBm.bmWidth==32&&a.dsBm.bmHeight==32&&a.dsBm.bmBitsPixel==32);
        assert(!memcmp(a.dsBm.bmBits,b.dsBm.bmBits,4096));
        assert(count()==old+i+1);
    }
    for(int i=0;i<16;i++){assert(DeleteObject(icons[i]));assert(DeleteObject(original[i]));}
    assert(count()==start);
    puts("16 icons matched, 65536 pixel bytes, stable cache and clean shutdown");
}
