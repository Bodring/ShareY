#pragma once
// Rasterize installed symbols only. Missing glyphs fall back to Mono.
static BOOL windowsTile(int id,HBITMAP bmp,BYTE *pixels,int size,COLORREF ink){
    static const WCHAR glyph[]={
        0xe81c,0xe722,0xe714,0xef3c,0xe799,0xe793,0xe73e,0xe765,0xe8b7,0xe8a1,0xe790,0xe838,
        0xe700,0xe72b,0xe72a,0,0xe712,0xe921,0xe922,0xe923,0xe711,0,0xe713,0xe737,
        0xe7e8,0xe7f4,0xe737,0xe8b2,0xe71a,0xe72c,0xe8a7,0xe8c8,0xe71b,0xe76c,0xe70d,0xe73e,
        0xe799,0,0,0xe8b0,0xe739,0xea3a,0xe738,0xe8ad,0xe76d,0xe8d2,0xe8bd,0,
        0xe91b,0xe8c8,0xe76e,0xe962,0xe7e6,0xe75c,0,0xe80a,0xe721,0xe754,
        0xe946,0xe74e,0xe7a7,0xe7a6,0xe74d,0xe734,0xe735,0xe8f4,0,0xe840,0xe841
    };
    _Static_assert(ARRAYSIZE(glyph)==NROLE,"Windows symbol coverage");
    if(!glyph[id])return FALSE;
    HDC dc=CreateCompatibleDC(NULL);if(!dc)return FALSE;
    HFONT font=CreateFontW(-size,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe MDL2 Assets");
    HGDIOBJ old=SelectObject(dc,bmp),prev=font?SelectObject(dc,font):NULL;
    RECT r={0,0,size,size};WORD index=0;BOOL visible=FALSE;
    if(prev&&GetGlyphIndicesW(dc,glyph+id,1,&index,GGI_MARK_NONEXISTING_GLYPHS)==1&&index&&index!=0xffff){
        PatBlt(dc,0,0,size,size,BLACKNESS);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
        DrawTextW(dc,glyph+id,1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);GdiFlush();
        for(int i=0;i<size*size;i++,pixels+=4){
            int a=pixels[1];pixels[3]=a;visible|=a>32;
            pixels[0]=(GetBValue(ink)*a+127)/255;pixels[1]=(GetGValue(ink)*a+127)/255;pixels[2]=(GetRValue(ink)*a+127)/255;
        }
    }
    if(prev)SelectObject(dc,prev);
    SelectObject(dc,old);DeleteDC(dc);if(font)DeleteObject(font);
    return visible;
}
