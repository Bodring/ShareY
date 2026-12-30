#pragma once
// Original toolbar coordinates are logical units. Measure the realised GDI
// font once at layout time, then use one table for painting and hit testing.
static struct {
    int row,bar,tab,alpha,hex,head,middle,foot,channel,clear,colorWidth,colorHeight,numericWidth,popupHeight;
} pvMark;
static int pvMarkWidth(HDC dc,LPCWSTR text){
    SIZE extent={0};GetTextExtentPoint32W(dc,text,lstrlenW(text),&extent);
    return (extent.cx*100+mbp.scale-1)/mbp.scale;
}
// A and B denote ink and bold, not headings. Keep their chosen family and
// weight, but fit them inside the 17-unit colour swatch even at 125% text.
static HFONT pvMarkLetter(HDC dc){
    HFONT font=headingFontPx(&cfg,max(8,mbPx(14)));
    if(!font)return NULL;
    HGDIOBJ old=SelectObject(dc,font);
    SIZE size={0};GetTextExtentPoint32W(dc,L"A",1,&size);
    SelectObject(dc,old);
    int need=max(size.cx,size.cy),limit=mbPx(17);
    LOGFONTW face;
    if(need>limit&&GetObjectW(font,sizeof(face),&face)){
        face.lfHeight=-max(5,abs(face.lfHeight)*limit/need);
        HFONT fitted=CreateFontIndirectW(&face);
        if(fitted){DeleteObject(font);font=fitted;}
    }
    return font;
}
static void pvMarkPopup(int key,int *width,int *height){
    mbPopupSize(key,width,height);
    if(mbIsColor(key)){*width=pvMark.colorWidth;*height=pvMark.colorHeight;}
    else if(key==MBP_FACE)*height+=pvMark.head;
    else if(mbIsNumber(key)){
        *width=pvMark.numericWidth;*height+=pvMark.head+pvMark.middle+pvMark.foot;
    }
}
static int pvMarkToolbar(int sizes[],const int *ids,int count,int scale,int room){
    HDC dc=CreateCompatibleDC(NULL);if(!dc)return 0;
    int wide=0,available=max(lb.box.top-lb.work.top,lb.work.bottom-lb.box.bottom);
    int base[MBP_LAST];memcpy(base,sizes,sizeof(base));
    for(int pass=0;pass<8;pass++){
        if(scale<42){wide=0;break;}
        if(scale!=mbp.scale){mbForgetFonts();mbp.scale=scale;}
        if(!mbp.body)mbp.body=captureFont(mbPx(13),CAP_POPUP);
        if(!mbp.body){wide=0;break;}
        HGDIOBJ old=SelectObject(dc,mbp.body);
        if(!mbp.digitMid)mbp.digitMid=captionMid(dc,L'0');
        TEXTMETRICW tm={0};GetTextMetricsW(dc,&tm);
        pvMark.row=(tm.tmHeight*100+scale-1)/scale+4;
        pvMark.bar=max(28,pvMark.row)+8;
        pvMark.tab=max(0,pvMark.row-26);pvMark.alpha=max(0,pvMark.row-19);pvMark.hex=max(0,pvMark.row-29);
        pvMark.head=max(0,pvMark.row-24);pvMark.middle=max(0,pvMark.row-25);pvMark.foot=max(0,pvMark.row-22);
        int tabWidth=0,hexWidth=0,channel=0;
        for(int i=MBP_SPECTRUM;i<=MBP_CHANNELS;i++)tabWidth=max(tabWidth,pvMarkWidth(dc,mbLabel(i)));
        for(LPCWSTR digit=L"0123456789ABCDEF";*digit;digit++){
            WCHAR sample[]=L"#00000000|";for(int j=1;j<=8;j++)sample[j]=*digit;
            hexWidth=max(hexWidth,pvMarkWidth(dc,sample));
        }
        for(LPCWSTR ch=L"RGBA";*ch;ch++){
            WCHAR sample[]=L"A   888";sample[0]=*ch;channel=max(channel,pvMarkWidth(dc,sample));
        }
        pvMark.channel=max(68,channel+19);pvMark.clear=max(104,pvMarkWidth(dc,mbLabel(MBP_LAST))+10);
        pvMark.colorWidth=max(268,max((tabWidth+8)*3+24,hexWidth+10+pvMark.clear+62));
        pvMark.colorHeight=292+pvMark.tab+pvMark.alpha+pvMark.hex;
        pvMark.numericWidth=max(222,pvMarkWidth(dc,L"8 – 384     ·     ←   →")+28);
        wide=10;
        for(int j=0;j<count;j++){
            int id=ids[j];
            sizes[id]=base[id];
            if(mbIsNumber(id)){
                int title=pvMarkWidth(dc,id==MBP_STRENGTH?barLabel(mbp.tool):mbLabel(id));
                pvMark.numericWidth=max(pvMark.numericWidth,title+95);
                LPCWSTR sample=id==MBP_SIZE?L"384 px":id==MBP_RADIUS?L"◜ 200":id==MBP_OPACITY?L"100%":L"88 px";
                sizes[id]=max(sizes[id],pvMarkWidth(dc,sample)+21);
            }
            wide+=sizes[id]+3;
        }
        SelectObject(dc,old);
        // Reserve one contiguous area on the same side of the main strip for
        // the property row and its largest menu. Round each gap as in mbOpen.
        int span=wide-3;pvMark.popupHeight=0;
        for(int j=0;j<count;j++){
            int id=ids[j],width,height;
            if(id==MBP_BOLD||id==MBP_HEAD)continue;
            pvMarkPopup(id,&width,&height);
            span=max(span,width);pvMark.popupHeight=max(pvMark.popupHeight,height);
        }
        int needed=mbPx(pvMark.bar)+mbPx(pvMark.popupHeight)+2*mbPx(4);
        if(mbPx(span)<=room&&needed<=available)break;
        int limit=min(room*100/span,available*100/(pvMark.bar+pvMark.popupHeight+8));
        scale=min(scale-1,limit);
        wide=0;
    }
    DeleteDC(dc);return wide;
}
static RECT pvMarkRect(int key,int x,int y,int width,int height){
    if(mbIsColor(mbp.menu)){
        int extra=pvMark.colorWidth-268;
        if(key>=MBP_SPECTRUM&&key<=MBP_CHANNELS){
            int i=key-MBP_SPECTRUM;
            x+=extra*i/3;width+=extra*(i+1)/3-extra*i/3;height+=pvMark.tab;
        }else{
            y+=pvMark.tab;
            if(key>=MBP_ITEM){
                int i=(key-MBP_ITEM)%6;
                x+=extra*i/6;width+=extra*(i+1)/6-extra*i/6;
            }else if(key==MBP_SV)width+=extra;
            else if(key==MBP_HUE)x+=extra;
            else if(key>=MBP_R&&key<=MBP_A){
                x=pvMark.channel;width=pvMark.colorWidth-10-x;
                int grow=max(0,pvMark.row-height);height+=grow;if(key!=MBP_A)y-=grow/2;
            }else if(key>=MBP_HEX&&key<=MBP_SAMPLE){
                int shift=extra-(pvMark.clear-104);
                if(key==MBP_HEX)width+=shift;else x+=shift;
                if(key==MBP_CLEAR)width=pvMark.clear;
                y+=pvMark.alpha;height+=pvMark.hex;
            }
        }
    }else if(mbp.menu==MBP_FACE){
        if(key>=MBP_ITEM)y+=pvMark.head;else height+=pvMark.head;
    }else if(mbIsNumber(mbp.menu)){
        int extra=pvMark.numericWidth-222;
        if(key==MBP_VALUE||key==MBP_MORE)x+=extra;
        if(!key||key==MBP_SLIDER)width+=extra;
        if(key>=MBP_SLIDER&&key<=MBP_MORE){y+=pvMark.head;height+=pvMark.middle;}
        else if(!key&&y>7){y+=pvMark.head+pvMark.middle;height+=pvMark.foot;}
        else height+=pvMark.head;
    }
    RECT r={mbPx(x),mbPx(y),mbPx(x+width),mbPx(y+height)};
    // Round tab height once, independently of the offset of the top inset.
    if(key>=MBP_SPECTRUM&&key<=MBP_CHANNELS)r.bottom=r.top+mbPx(height);
    // Match the parity of the digit height for equal whole-pixel padding.
    // This field has a free gap before the slider, shared by paint and hit tests.
    if(key==MBP_VALUE&&mbp.digitMid>0&&((r.bottom-r.top+mbp.digitMid)&1))r.bottom++;
    OffsetRect(&r,mbp.pop.left,mbp.pop.top);return r;
}
