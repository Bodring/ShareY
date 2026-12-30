#pragma once
// Offscreen fixtures. Do not register shortcuts, capture pixels or touch a user profile.
static BOOL discoveryCheck(FILE *log){
    if(!testing||shot.ctl||shot.busy)return FALSE;
    Settings saved=cfg;int language=currentLanguage,uses=guideUses;
    Session session={.cmd=SY_REGION,.width=1440,.height=900,.phase=PRESENTED};
    shot.ctl=&session;shot.haveFrame=shot.quick=shot.down=TRUE;shot.decision=(HANDLE)1;
    shot.start=(POINT){30,64};shot.last=(POINT){530,430};
    cfg.v[QUICK]=1;cfg.spaceText=FALSE;cfg.hideTips=FALSE;guideUses=0;
    shot.source=CreateCompatibleDC(NULL);
    Scratch z={0};BOOL ok=shot.source&&makeScratch(&z,(RECT){0,0,720,440},NULL);
    if(ok){
        SelectionMark first=selectionMark();guideUses=2;
        SelectionMark learned=selectionMark();shot.review=TRUE;
        SelectionMark review=selectionMark();LPCWSTR reviewHint=editorStageHint();cfg.hideTips=TRUE;
        SelectionMark off=selectionMark();guideUses=0;shot.review=FALSE;
        if(!first.holdCue||learned.holdCue||!wcsstr(first.label,discovery(GUIDE_HOLD))||
           wcsstr(review.label,discovery(GUIDE_ENTER))||!wcsstr(reviewHint,L"Enter")||wcsstr(off.label,discovery(GUIDE_ENTER))||
           selectionMark().holdCue)ok=FALSE;
        cfg.hideTips=FALSE;shot.down=FALSE;
        for(int lang=0;lang<LANG_COUNT&&ok;lang++)for(int pass=0;pass<2;pass++){
            currentLanguage=lang;readBarLayout();
            arrangeLaunchBar((RECT){0,0,1440,900},100);
            shot.paper=pass%2?RGB(29,34,41):RGB(243,246,250);
            shot.ink=pass%2?RGB(240,246,255):RGB(28,31,39);
            shot.accent=RGB(50,154,250);
            for(int id=1;id<=LB_TOOLS;id++){
                lb.hover=id;barTip(mainWnd);
                if(!lb.detail||IsRectEmpty(&lb.tip)||lb.tip.left<0||lb.tip.right>1440||
                   lb.tip.top<0||lb.tip.bottom>900||!!lb.swatch!=(id==14||id>=17)){
                    fprintf(log,"tooltip %d %d %d failed\n",id,lang,pass);ok=FALSE;break;
                }
                paintToolTip(z.c.dc,shot.paper,shot.ink);
            }
            cfg.hideTips=TRUE;barTip(mainWnd);
            if(lb.detail||lb.swatch||!lb.heading[0])ok=FALSE;
            cfg.hideTips=FALSE;endLaunchBar();
        }
        if(ok){
            currentLanguage=0;readBarLayout();arrangeLaunchBar((RECT){0,0,720,440},100);
            HDC d=z.c.dc;sampleRect(d,0,0,720,440,RGB(55,67,84));
            int ids[]={8,12,14,18,20,21};
            for(int i=0;i<6;i++){
                lb.hover=ids[i];barTip(mainWnd);
                OffsetRect(&lb.tip,24+350*(i%2)-lb.tip.left,12+134*(i/2)-lb.tip.top);
                paintToolTip(d,shot.paper,RGB(86,98,114));
            }
            infoPlate(d,(RECT){22,402,698,429},first.label);
            GdiFlush();BITMAPFILEHEADER h={.bfType=0x4d42,.bfOffBits=54,.bfSize=54+720*440*4};
            BITMAPINFOHEADER info={.biSize=40,.biWidth=720,.biHeight=-440,.biPlanes=1,.biBitCount=32};
            FILE *out=fopen("native-103.bmp","wb");
            if(out){fwrite(&h,sizeof(h),1,out);fwrite(&info,40,1,out);fwrite(z.c.pixels,4,720*440,out);fclose(out);}
            endLaunchBar();
        }
    }
    dropScratch(&z);dropPixels();ZeroMemory(&shot,sizeof(shot));
    currentLanguage=language;cfg=saved;guideUses=uses;
    if(ok)fprintf(log,"capture cues and 22 tools x 6 languages x 2 backgrounds OK\n");
    return ok;
}
