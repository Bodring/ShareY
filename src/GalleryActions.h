#pragma once
// Selections may span months within the current filter. Inspect them only on an explicit
// request, never while scrolling or painting. No new directories are opened.
static AlFile *alSelectedFile(BOOL *allStarred){
    if(al->selected==1&&al->focus&&al->focus->selected){
        *allStarred=!!(al->focus->tags&1);return al->focus;
    }
    AlFile *first=NULL;
    *allStarred=TRUE;
    for(int i=0;i<al->months;i++){
        AlMonth *m=al->w->months+i;if(!m->loaded)continue;
        for(int j=0;j<m->n;j++){
            AlFile *f=m->files+j;if(!f->selected)continue;
            if(!first)first=f;
            if(!(f->tags&1)){*allStarred=FALSE;return first;}
        }
    }
    return first;
}
static void alFavoriteSelection(BOOL add){
    if(!al->selected)return;
    for(int i=0;i<al->months;i++){
        AlMonth *m=al->w->months+i;if(!m->loaded)continue;
        for(int j=0;j<m->n;j++){
            AlFile *f=m->files+j;
            if(f->selected&&!!(f->tags&1)!=add)alSetTags(f,1,add);
        }
    }
    al->dirty=TRUE;
    if(al->tab==1&&!add)alSelectNone();
    if(!alSave()&&al)changePage(0);
    alRedraw();
}
// Pass the file to an isolated, short-lived worker only on explicit request.
static void alOcr(AlFile *file){
    if(testing||!al)return;
    BOOL starred;
    if(!file&&al->selected==1)file=alSelectedFile(&starred);
    if(!file||file->kind!=1)return;
    if(!alSafeFile(file->path)){report(mainWnd,T(207));return;}
    OcrRequest request={.language=currentLanguage,.background=ui.bg,.foreground=ui.fg,
        .field=ui.fill,.accent=ui.activePage,.onAccent=ui.onAccent};
    if(FAILED(StringCchCopyW(request.path,MAX_PATH,file->path))){report(mainWnd,T(207));return;}
    HANDLE process=alStartOcr(&request,TRUE);
    if(process)CloseHandle(process);else report(mainWnd,T(207));
}
static void alResetFilters(void){
    al->filter=al->tab=al->period=0;al->searchText=FALSE;al->calendar=0;
    SetDlgItemTextW(mainWnd,AL_FIND,L"");alReset();SetFocus(mainWnd);
}
static void alOptions(POINT pt){
    const int days[]={0,7,30,90};
    WCHAR labels[4][96];
    Entry items[12]={{4500,3,0,gj(al->searchText?GJ_NAME:GJ_TEXT)},{0}};
    WCHAR dates[4][64];
    for(int i=0;i<4;i++){
        StringCchPrintfW(dates[i],64,L"%s%s",al->period==i?L"✓  ":L"",alPeriodName(i));
        items[i+2]=(Entry){4510+i,7,0,dates[i]};
    }
    items[6]=(Entry){4514,7,0,alPeriodName(4)};
    for(int i=0;i<4;i++){
        WCHAR text[88];StringCchPrintfW(text,88,gj(i?GJ_DAYS:GJ_OFF),days[i]);
        StringCchPrintfW(labels[i],96,L"%s%s",expireDays==days[i]?L"✓  ":L"",text);
        items[i+8]=(Entry){4501+i,7,0,labels[i]};
    }
    int cmd=alMenu(items,ARRAYSIZE(items),pt);
    if(al&&cmd>=4510&&cmd<=4514){
        if(cmd==4514){alResetFilters();return;}
        alPeriod(cmd-4510);
        alReset();return;
    }
    if(!al||cmd<4500||cmd>4504)return;
    if(cmd==4500){
        al->searchText=!al->searchText;alReset();SetFocus(GetDlgItem(mainWnd,AL_FIND));return;
    }
    int value=days[cmd-4501];
    if(value==expireDays)return;
    if(value){
        WCHAR question[320];StringCchPrintfW(question,320,gj(GJ_CONFIRM),value);
        if(MessageBoxW(mainWnd,question,NAME,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES||!al)return;
    }
    int previous=expireDays;expireDays=value;
    if(!storePrefs(&cfg)){expireDays=previous;report(mainWnd,gw(GW_ERR));return;}
    alScheduleExpiry();
}
static void alExport(AlFile *one,POINT pt){
    const int limits[]={720,1080,1920,2560,3840};
    WCHAR labels[10][32];Entry items[10];
    WCHAR *key=one?one->path:NULL;
    for(int i=0;i<10;i++){
        StringCchPrintfW(labels[i],32,L"%s   ·   %d px",i<5?L"PNG":L"JPEG",limits[i%5]);
        items[i]=(Entry){4600+i,7,0,labels[i]};
    }
    int cmd=alMenu(items,10,pt);
    if(!al||cmd<4600||cmd>=4610)return;
    WCHAR dir[MAX_PATH];AlWorker *w=al->w;InterlockedIncrement(&w->refs);
    BOOL ready=alPickFolder(mainWnd,dir)&&al&&al->w==w;
    alRelease(w);
    if(!ready)return;
    if(!alSafeDir(dir)){report(mainWnd,gw(GW_ERR));return;}
    AlJob *j=&al->copies;
    if(j->count>j->done)return;
    alCancelJob(j);j->limit=limits[(cmd-4600)%5]*(cmd<4605?1:-1);
    StringCchCopyW(j->folder,MAX_PATH,dir);
    for(int i=0;i<al->months;i++){
        AlMonth *m=w->months+i;if(!m->loaded)continue;
        for(int k=0;k<m->n;k++){
            AlFile *f=m->files+k;
            if(f->kind==1&&(key?f->path==key:f->selected)&&!alEnqueue(j,f->path)){
                alCancelJob(j);report(mainWnd,gw(GW_ERR));return;
            }
        }
    }
    alRedraw();
}
enum { AL_STAR_ONE=4401,AL_STAR_MANY,AL_ADD_SET,AL_TIMELINE,AL_REMOVE_SET,AL_CLOUD,AL_TOGGLE,AL_OCR,AL_EXPORT,AL_TRIM,AL_PREVIEW,AL_PIXELS,AL_EDIT,AL_PIN,AL_COMPARE,AL_COPY_AS,AL_ACTION_CAP=26 };
static void alCopyAs(AlFile *f,POINT pt){
    AlWorker *w=al->w;WCHAR *key=f->path;
    Entry items[]={{4610,3,0,L"Base64"},{4611,3,0,L"Data URI"},{4612,3,0,L"Markdown   ·   file:///"}};
    int cmd=alMenu(items,ARRAYSIZE(items),pt);
    if(cmd<4610||cmd>4612||!al||w!=al->w||!(f=alByPath(key)))return;
    alShowImage(f,VIEW_BASE64+cmd-4610);
}
static int alActionList(Entry items[AL_ACTION_CAP],BOOL starred,AlFile *hit){
    BOOL many=(!hit||hit->selected)&&al->selected>1;
    int n=0;
    if(!many){
        items[n++]=(Entry){112,11,0,discovery(GUIDE_OPEN)};
        items[n++]=(Entry){300,7,300,NULL};
        if(alFiltered())items[n++]=(Entry){AL_TIMELINE,7,0,gw(GW_OPEN)};
        items[n++]=(Entry){0};
    }
    if(hit)items[n++]=(Entry){AL_TOGGLE,7,0,gw(hit->selected?GW_UNSELECT:GW_SELECT)};
    items[n++]=(Entry){301,15,0,many?discovery(GUIDE_FILES):galleryLabel(301)};
    items[n++]=(Entry){302,3,0,many?discovery(GUIDE_PATHS):galleryLabel(302)};
    if(many&&alPair())items[n++]=(Entry){AL_COMPARE,7,0,gl(GL_COMPARE)};
    if(!many&&(hit?hit->kind==1:al->selectedImages==1)){
        items[n++]=(Entry){AL_PIXELS,3,0,gl(GL_IMAGE)};
        items[n++]=(Entry){AL_COPY_AS,3,0,gl(GL_AS)};
        items[n++]=(Entry){AL_PREVIEW,7,0,gl(GL_PREVIEW)};
        items[n++]=(Entry){AL_OCR,3,0,gw(GW_OCR)};
        items[n++]=(Entry){AL_EDIT,7,0,gl(GL_MARKUP)};
        items[n++]=(Entry){AL_PIN,7,0,gl(GL_OVER)};
    }
    if(al->copies.done==al->copies.count&&(many||!hit?al->selectedImages>0:hit->kind==1))
        items[n++]=(Entry){AL_EXPORT,7,0,gj(GJ_EXPORT)};
    if(!many){
        BOOL all=FALSE;AlFile *file=hit?hit:alSelectedFile(&all);
        if(file&&file->path&&file->kind==3&&!_wcsicmp(PathFindExtensionW(file->path),L".mp4"))
            items[n++]=(Entry){AL_TRIM,7,0,videoLabel(41)};
    }
    items[n++]=(Entry){AL_CLOUD,7,0,gw(GW_CLOUD)};
    items[n++]=(Entry){0};
    items[n++]=(Entry){many?AL_STAR_MANY:AL_STAR_ONE,7,0,many?
        discovery(starred?GUIDE_UNSTAR:GUIDE_STAR):gw(starred?GW_UNSTAR:GW_STAR)};
    items[n++]=(Entry){AL_ADD_SET,7,0,gw(GW_ADD)};
    if(al->tab==2&&al->album>=0)items[n++]=(Entry){AL_REMOVE_SET,7,0,gw(GW_REMOVE)};
    return n;
}
static void alContext(int idx,POINT pt){
    if(testing||idx>=al->n)return;
    AlWorker *session=al->w;
    AlFile *hit=idx>=0?al->cells[idx].file:NULL;
    BOOL single=hit&&!hit->selected,starred=hit&&(hit->tags&1);
    AlFile *f=single?hit:alSelectedFile(&starred);if(!f)return;
    WCHAR *key=f->path,*target=hit?hit->path:NULL;
    Entry actions[AL_ACTION_CAP];int n=alActionList(actions,starred,hit);
    int cmd=alMenu(actions,n,pt);
    if(!cmd||!al||session!=al->w||!(f=alByPath(key)))return;
    AlFile *one=single?f:NULL;
    switch(cmd){
    case AL_TOGGLE:alSelect(alIndex(alByPath(target)),TRUE,FALSE);break;
    case 112:case 300:alOpen(f,cmd==300);break;
    case 301:case 302:alCopy(cmd==302,one);break;
    case AL_STAR_ONE:alStar(f);break;
    case AL_STAR_MANY:alFavoriteSelection(!starred);break;
    case AL_ADD_SET:alBooks(pt,TRUE,one);break;
    case AL_TIMELINE:al->tab=al->filter=al->period=0;SetDlgItemTextW(mainWnd,AL_FIND,L"");alReset();
        al->at=alWhich(f->date/100);al->focus=f;al->jump=f;break;
    case AL_PREVIEW:alPreview(f);break;
    case AL_COMPARE:alShowImage(NULL,VIEW_COMPARE);break;
    case AL_EDIT:alShowImage(f,VIEW_EDIT);break;
    case AL_PIN:alShowImage(f,VIEW_PIN);break;
    case AL_PIXELS:alShowImage(f,VIEW_COPY);break;
    case AL_COPY_AS:alCopyAs(f,pt);break;
    case AL_OCR:alOcr(f);break;
    case AL_TRIM:movieDialog(f->path);break;
    case AL_EXPORT:alExport(one,pt);break;
    case AL_CLOUD:alSendSelection(one);break;
    case AL_REMOVE_SET:alAssign(al->album,FALSE,one);break;
    }
}
