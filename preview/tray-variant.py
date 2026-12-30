"""Reuse the native menu, input loop and command IDs in Preview's M1 tray."""
# Validate the embedded icon sheet on startup, allocate individual backup
# bitmaps only when a menu or control actually falls back to one.
trim('tray.c','static BOOL loadIcons(void){','static void setup(POINT pt){')
patch('tray.c',
      ('static HBITMAP icons[16];','static HBITMAP icons[16];\n#include "PreviewGlyphs.h"'),
      ('SelectObject(src,icons[e->image])','SelectObject(src,pvLegacyIcon(e->image))'),
      ('i<16;i++)DeleteObject(icons[i]);','i<16;i++)if(icons[i])DeleteObject(icons[i]);'))
patch('sheet.h',('SelectObject(src,icons[e->image])','SelectObject(src,pvLegacyIcon(e->image))'))
patch('ui.h',('SelectObject(src,icons[image])','SelectObject(src,pvLegacyIcon(image))'))
patch('SearchUI.h',('&&icons[legacy])','&&pvLegacyIcon(legacy))'))
# setup() is also used by legacy gallery sheets. Only the tray and its
# flyouts request the popup role. releaseStyle still owns the title font.
patch('tray.c',
      ('static void setup(POINT pt){', 'static void pvSetupMenu(POINT pt,BOOL trayMenu){'),
      ('font=settingFontPx(px(13),menuFace);\n}',
       'font=trayMenu?pvTrayFont(14):settingFontPx(px(13),menuFace);\n}\n'
       'static void setup(POINT pt){pvSetupMenu(pt,FALSE);}'),
      ('setup(pt);HMENU', 'pvSetupMenu(pt,TRUE);HMENU'),
      ('if(m1->CtlType==ODT_MENU){', 'if(pvTrayMeasure(m1))return TRUE;\n        if(m1->CtlType==ODT_MENU){'),
      ('WCHAR hint[80];keyDescription(', 'if(pvTrayFallback)SelectObject(d->hDC,pvTrayFallback->small);\n        WCHAR hint[80];keyDescription('))
patch('sheet.h',
      ('static void sheetPrepare(', '#include "PreviewTrayMenu.h"\nstatic void sheetPrepare('),
      ('p->small=appFontPx(sheetPx(p,12)', 'p->small=pvTrayLayer(p)?pvTrayFont(13):appFontPx(sheetPx(p,12)'),
      ('p->icon=CreateFontW(-sheetPx(p,11)', 'if(!pvTrayLayer(p))p->icon=CreateFontW(-sheetPx(p,11)'),
      ('    int widest=sheetPx(p,mode==SHEET_TRAY?240:212);',
       '    int widest=pvTrayLayer(p)?pvTrayLayout(p):sheetPx(p,212);'),
      ('max(5,sheetPx(p,9)):p->step', 'max(5,sheetPx(p,pvTrayLayer(p)?12:9)):p->step'),
      ('        SelectObject(d,p->text);',
       '        if(pvTrayLayer(p)){int span=pvTrayWidth(p,d,r);widest=max(widest,span);continue;}\n'
       '        SelectObject(d,p->text);'),
      ('DeleteObject(p->small);DeleteObject(p->icon);', 'DeleteObject(p->small);if(p->icon)DeleteObject(p->icon);'),
      ('        sheetDiscard(root);menuAnchor=NULL;',
       '        MenuLayer *prior=pvTrayFallback;\n        pvTrayFallback=pvTrayLayer(root)?root:NULL;\n        menuAnchor=NULL;'),
      ('        return TrackPopupMenuEx(menu,', '        UINT selected=TrackPopupMenuEx(menu,'),
      ('pt.x,pt.y,owner,NULL);', 'pt.x,pt.y,owner,NULL);\n        pvTrayFallback=prior;sheetDiscard(root);return selected;'),
      ('static void sheetDraw(MenuLayer *p,HDC dc){',
       'static void sheetDraw(MenuLayer *p,HDC dc){\n    if(pvTrayLayer(p)){pvTrayDraw(p,dc);return;}'),
      ('    p->pixelRadius=pixelPopup(w,',
       '    if(pvTrayLayer(p))pvTrayClip(p,w);\n    else p->pixelRadius=pixelPopup(w,'))
