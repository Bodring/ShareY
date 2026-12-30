"""M1 capture surfaces. Only rewrite copies in the isolated Preview tree."""
def panel_part(file, start, end, content):
    path = src / file
    text = path.read_text("utf-8-sig")
    first = text.index(start)
    last = text.index(end, first + len(start))
    path.write_text(text[:first] + content + "\n" + text[last:], "utf-8-sig")

# Keep the original capture lifecycle, command dispatch and hit testing. The
# keyboard focus name replaces the always-on-top stock tooltip window.
panel_part("AfterShot.h", "    if(create&&!testing)c->tips=", "}\nstatic int cardHit",
           "    (void)create;pvPanelShape(c->w,bounds.right,bounds.bottom,pvPanelRadius(c->dpi));")
panel_part("AfterShot.h", "static void cardPaint(", "static void saveCard(", '#include "PreviewShotPanel.h"')
patch("AfterShot.h",
      ('HWND w,tips;', 'HWND w;'),
      ('static void cardLayout(', 'static int pvPanelRadius(UINT dpi);\n'
       'static void pvPanelShape(HWND w,int width,int height,int radius);\nstatic void cardLayout('),
      ('r.top=r.bottom-1-max(2,cardPx(c,3));', 'r=pvCardProgress(c,r);'),
      ('c->pinned=!c->pinned;cardSchedule(c);', 'c->pinned=!c->pinned;pvCardName(c);cardSchedule(c);'),
      ('c->hot=c->focused?CARD_COPY:0;cardSchedule(c);', 'c->hot=c->focused?CARD_COPY:0;pvCardName(c);cardSchedule(c);'),
      ('c->hot=id;InvalidateRect(w,NULL,FALSE);return 0;', 'c->hot=id;pvCardName(c);InvalidateRect(w,NULL,FALSE);return 0;'),
      ('DWORD rounded=2;', 'DWORD rounded=1;'))

panel_part("CaptureMenu.h", "    int x=(m.rcWork.left+m.rcWork.right)/2;", "    showCountdown(seconds);",
           "    countdown.badge=pvTimerCreate(m.rcWork);")
patch("CaptureMenu.h",
      ('static void showCountdown(', '#include "PreviewCountdown.h"\nstatic void showCountdown('),
      ('if(countdown.badge)SetWindowTextW(countdown.badge,text);',
       'if(countdown.badge){SetWindowTextW(countdown.badge,text);InvalidateRect(countdown.badge,NULL,FALSE);}'))

# Keep the worker, native text selection, OCR result and cancellation code.
# The base class only holds controls, geometry, drawing and non-client messages.
panel_part("OcrWindow.h", "struct OcrDialog {", "    const std::vector<BYTE>* snapshot",
           '#include "PreviewOcrFrame.h"\nstruct OcrDialog : PreviewOcrFrame {')
panel_part("OcrWindow.h", "    HWND window{},label{}", "    std::thread job;", "    bool restorePicker=false;")
panel_part("OcrWindow.h", "        if(font)DeleteObject(font);", "    void display(){", "    }")
panel_part("OcrWindow.h", "        dpi=GetDpiForWindow(window);", "        for(auto& choice:choices)", "        createControls();")
panel_part("OcrWindow.h", "        dialog.background=CreateSolidBrush(", "        WNDCLASSW cls{};", "")
panel_part("OcrWindow.h", "    void draw(const DRAWITEMSTRUCT& item)", "        case WM_TIMER:", '''    LRESULT message(UINT msg,WPARAM a,LPARAM b){
        LRESULT result{};
        if(frameMessage(msg,a,b,result))return result;
        switch(msg){
        case WM_APP+12:{
            auto index=SendMessageW(picker,CB_GETCURSEL,0,0);
            if(!job.joinable()&&index>=0&&size_t(index)<choices.size()&&
               (choices[index].tag!=selectedTag||(a&&error)))start();
            return 0;
        }''')
patch("OcrWindow.h",
      (':request(data){}', ':PreviewOcrFrame(data){}'),
      ('SetWindowTextW(counts,line);InvalidateRect(flat,nullptr,FALSE);',
       'SetWindowTextW(counts,line);SendMessageW(flat,BM_SETCHECK,single?BST_CHECKED:BST_UNCHECKED,0);\n'
       '        InvalidateRect(flat,nullptr,FALSE);'),
      ('EnableWindow(copy,FALSE);EnableWindow(flat,FALSE);EnableWindow(picker,FALSE);',
       'restorePicker=GetFocus()==picker;if(restorePicker)SetFocus(output);\n'
       '        EnableWindow(copy,FALSE);EnableWindow(flat,FALSE);EnableWindow(picker,FALSE);'),
      ('display();EnableWindow(picker,TRUE);',
       'display();EnableWindow(picker,TRUE);\n                if(restorePicker&&GetFocus()==output)SetFocus(picker);'),
      ('SendMessageW(picker,CB_SETCURSEL,chosen,0);', 'SendMessageW(picker,CB_SETCURSEL,chosen,0);measureChoices();layout();'),
      ('if(LOWORD(a)==11&&HIWORD(a)==CBN_SELCHANGE)start();',
       'if(LOWORD(a)==11&&languageChange(HIWORD(a)))PostMessageW(window,WM_APP+12,HIWORD(a)==CBN_SELENDOK,0);'),
      ('if(!IsDialogMessageW(dialog.window,&m))', 'if(!dialog.commandKey(m)&&!IsDialogMessageW(dialog.window,&m))'),
      ('WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN',
       'WS_POPUP|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU|WS_CLIPCHILDREN'),
      ('dialog.px(650)),h=std::min<int>(work.bottom-work.top,dialog.px(460))',
       'std::max<int>(dialog.px(650),dialog.minimum().cx)),\n'
       '            h=std::min<int>(work.bottom-work.top,std::max<int>(dialog.px(460),dialog.minimum().cy))'))

# Preserve normal geometry. Enlarge only controls whose actual GDI text needs
# more room, and use the same rectangles for both pointer input and painting.
patch("RecPanel.h",
      ('for(int pass=0;pass<4;pass++){', 'for(int pass=0;pass<5;pass++){'),
      ('ARRAYSIZE(p->size),L"%s%s%ld × %ld",', 'ARRAYSIZE(p->size),pass<4?L"%s%s%ld × %ld":L"%s%s%ld×%ld",'),
      ('rec.whole?recWord(2):L"",', 'rec.whole&&pass<4?recWord(2):L"",'),
      ('rec.whole?L"   ":L"",', 'rec.whole&&pass<4?L"   ":L"",'),
      ('+recDip(compact?20:26);', '+recDip(pass==4?12:compact?20:26);'),
      ('p->cy=h+2*p->pad;p->radius=min(p->cy/2,recDip(p->style.radius));\n        TEXTMETRICW metrics={0};',
       'TEXTMETRICW metrics={0};'),
      ('p->baseline=(p->cy-metrics.tmHeight)/2+metrics.tmAscent;',
       'h=max(h,metrics.tmHeight+recDip(8));\n'
       '        p->cy=h+2*p->pad;p->radius=min(p->cy/2,recDip(p->style.radius));\n'
       '        p->baseline=(p->cy-metrics.tmHeight)/2+metrics.tmAscent;'))
patch("MarkBar.h",
      ('static void markBarLayout(', '#include "PreviewMarkMetrics.h"\nstatic void markBarLayout('),
      ('static const int sizes[]={0,44,44,44,', 'int sizes[]={0,44,44,44,'),
      ('if(scale!=mbp.scale){mbForgetFonts();mbp.scale=scale;}',
       'wide=pvMarkToolbar(sizes,ids,count,scale,room);if(!wide)return;'),
      ('height=mbPx(36),space=max(1,mbPx(2))', 'height=mbPx(pvMark.bar),space=max(1,mbPx(4))'),
      ('int need=height+mbPx(295);', 'int need=height+mbPx(pvMark.colorHeight)+space;'),
      ('int y=mbp.box.bottom+mbPx(3);', 'int y=mbp.box.bottom+mbPx(4);'),
      ('y=mbp.box.top-mbPx(height+3);', 'y=mbp.box.top-mbPx(height)-mbPx(4);'),
      ('x+mbPx(at+sizes[id]),y+mbPx(32)', 'x+mbPx(at+sizes[id]),y+height-mbPx(4)'),
      ('    int l=mbp.pop.left,t=mbp.pop.top;\n    mbp.key[key]=(RECT){l+mbPx(x),t+mbPx(y),l+mbPx(x+width),t+mbPx(y+height)};',
       '    mbp.key[key]=pvMarkRect(key,x,y,width,height);'),
      ('    RECT anchor=mbp.key[key];', '    pvMarkPopup(key,&width,&height);\n    RECT anchor=mbp.key[key];'))
patch("MarkBarPaint.h",
      ('if(!mbp.bold)mbp.bold=headingFontPx(&cfg,max(8,mbPx(14)));', 'if(!mbp.bold)mbp.bold=pvMarkLetter(dc);'),
      ('    int l=mbp.pop.left,t=mbp.pop.top;\n    RECT r={l+mbPx(x),t+mbPx(y),l+mbPx(x+width),t+mbPx(y+height)};',
       '    RECT r=pvMarkRect(0,x,y,width,height);'),
      ('mbp.pop.top+mbPx(275)', 'mbp.pop.bottom-mbPx(17)'),
      ('mbp.pop.top+mbPx(282)', 'mbp.pop.bottom-mbPx(10)'),
      ('int y=mbPx(36)+MulDiv(mbp.scroll', 'int y=mbp.key[MBP_ITEM].top-mbp.pop.top+MulDiv(mbp.scroll'))
