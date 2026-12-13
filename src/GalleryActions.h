#pragma once
// Selections may span filters and months. Inspect them only on an explicit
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
    WCHAR args[MAX_PATH*2+140];
    if(FAILED(StringCchPrintfW(args,ARRAYSIZE(args),L"\"%s\" --ocr \"%s\" %s %lu %lu %lu %lu %lu",
        engine,file->path,languageTags[currentLanguage],ui.bg,ui.fg,ui.fill,ui.activePage,ui.onAccent))){report(mainWnd,T(207));return;}
    STARTUPINFOW si={.cb=sizeof(si)};PROCESS_INFORMATION pi={0};
    if(!CreateProcessW(engine,args,NULL,NULL,FALSE,0,NULL,dataDir,&si,&pi)){report(mainWnd,T(207));return;}
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
}
enum { AL_STAR_ONE=4401,AL_STAR_MANY,AL_ADD_SET,AL_TIMELINE,AL_REMOVE_SET,AL_CLOUD,AL_TOGGLE,AL_OCR,AL_ACTION_CAP=15 };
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
    if(!many&&(hit?hit->kind==1:al->selectedImages==1))items[n++]=(Entry){AL_OCR,3,0,gw(GW_OCR)};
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
    case AL_TIMELINE:al->tab=al->filter=0;SetDlgItemTextW(mainWnd,AL_FIND,L"");alReset();
        al->at=alWhich(f->date/100);al->focus=f;al->jump=f;break;
    case AL_OCR:alOcr(f);break;
    case AL_CLOUD:alSendSelection(one);break;
    case AL_REMOVE_SET:alAssign(al->album,FALSE,one);break;
    }
}
