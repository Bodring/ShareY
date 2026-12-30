#pragma once
// The footer always owns the same strip so toggling a tile does not shift
// the grid, move hit targets or obscure the last scrolled row.
static LPCWSTR alActionRole(int id){
    switch(id){
        case AH_COMPARE:return L"utility/compare";
        case AH_TILE_EDIT:case AH_EDIT:return L"sharey/tool-arrow";
        case AH_TILE_OCR:case AH_OCR:return L"sharey/copy-text";
        case AH_PIN:case AH_TILE_PIN:return L"sharey/pin";
        case AH_TRIM:return L"sharey/tool-crop";
        case AH_PIXELS:case AH_TILE_COPY:case AH_COPY:return L"common/copy";
        case AH_ADD:return L"common/folder-add";
        case AH_EXPORT:return L"common/save";
        case AH_SEND:return L"common/open-folder";
        case AH_CANCEL:return L"common/close";
        case AH_ACTIONS:return L"common/menu";
        case AH_VIEW:case AH_PREVIEW:case AH_QUICK:return L"sharey/tool-magnify";
        case AH_SELECT_ALL:return L"common/check";
        case AH_RESET:return L"common/refresh";
    }
    return NULL;
}
static LPCWSTR alActionTitle(int id){
    switch(id){
        case AH_COMPARE:return gl(GL_COMPARE);
        case AH_EDIT:case AH_TILE_EDIT:return gl(GL_EDIT);
        case AH_TILE_OCR:case AH_OCR:return gw(GW_TEXT);
        case AH_TILE_PIN:case AH_PIN:return gl(GL_PIN);
        case AH_TRIM:return videoLabel(41);
        case AH_COPY:return al->selected>1?discovery(GUIDE_FILES):galleryLabel(301);
        case AH_PIXELS:case AH_TILE_COPY:return gl(GL_IMAGE);
        case AH_EXPORT:return gl(GL_EXPORT);
        case AH_SEND:return gw(GW_SEND);
        case AH_ADD:return gw(GW_ADD);
        case AH_CANCEL:return gl(GL_NONE);
        case AH_ACTIONS:return gl(GL_MORE);
        case AH_VIEW:return gl(GL_OPEN);
        case AH_PREVIEW:case AH_QUICK:return gl(GL_PREVIEW);
        case AH_SELECT_ALL:return gl(GL_SELECT);
        case AH_RESET:return gl(GL_RESET);
    }
    return L"";
}
static void alFootButton(HDC d,int id,int x,int y,int width,BOOL showText,BOOL primary){
    BOOL over=alHit(id,0,x,y,width,32);
    COLORREF ink=primary||over?ui.activePage:ui.ink;
    COLORREF fill=primary?mix(ui.fill,ui.activePage,over?26:16):over?ui.hi:ui.fill;
    if(over||primary||ui.contrast)buttonBox(d,x,y,width,32,radiusFor(32),fill,ui.contrast?ink:fill,primary);
    LPCWSTR caption=alActionTitle(id);
    int tw=showText?alLabelWidth(d,ui.body,caption):0;
    int left=x+(width-16-(showText?tw+7:0))/2;
    if(!utilityIcon(d,alActionRole(id),u(left),u(y+8),u(16),ink))
        textAt(d,left,y,16,32,L"•",ui.symbol,ink,DT_CENTER);
    if(showText)textAt(d,left+22,y,width-(left-x)-23,32,caption,ui.body,ink,0);
}
static AlFile *alSelectedFile(BOOL *allStarred);
static void alFooter(HDC d,int l,int r){
    int y=ui.ch-68,span=r-l;
    if(!al->naming&&!al->selected&&!al->n&&!al->selecting&&!alFiltered())return;
    box(d,l,y,span,48,radiusFor(48),ui.fill,ui.contrast?ui.ink:ui.edge);
    if(al->naming){
        alButton(d,AH_SAVE,0,r-146,y+8,95,gw(GW_SAVE),FALSE,TRUE);
        alButton(d,AH_CANCEL,0,r-42,y+8,34,L"\xE711",TRUE,FALSE);return;
    }
    if(!al->selected){
        int id=al->selecting?AH_CANCEL:alFiltered()&&!al->n?AH_RESET:AH_SELECT_ALL;
        int width=alLabelWidth(d,ui.body,alActionTitle(id))+41;
        if(al->selecting||width>span-286)width=34;
        LPCWSTR label=al->selecting?gl(GL_PREPARING):id==AH_RESET?gw(GW_NONE):gl(GL_HINT);
        textAt(d,l+14,y,span-width-28,48,label,ui.small,ui.dim,0);
        alFootButton(d,id,r-7-width,y+8,width,width>34,FALSE);return;
    }
    int actions[12],n=0;
    if(alPair())actions[n++]=AH_COMPARE;
    else if(al->selected==1){
        if(al->selectedImages){
            actions[n++]=AH_PREVIEW;actions[n++]=AH_PIXELS;actions[n++]=AH_OCR;
            actions[n++]=AH_EDIT;actions[n++]=AH_PIN;
        }else{
            actions[n++]=AH_VIEW;
            BOOL starred;AlFile *f=alSelectedFile(&starred);
            if(f&&f->kind==3&&!_wcsicmp(PathFindExtensionW(f->path),L".mp4"))actions[n++]=AH_TRIM;
        }
    }
    if(al->selected!=1||!al->selectedImages||span>=620)actions[n++]=AH_COPY;
    if(al->selectedImages&&al->copies.done==al->copies.count&&(al->selected>1||span>=690))actions[n++]=AH_EXPORT;
    actions[n++]=AH_SEND;
    if(al->selected>1||span>=580)actions[n++]=AH_ADD;
    actions[n++]=AH_ACTIONS;actions[n++]=AH_CANCEL;
    WCHAR count[96];
    StringCchPrintfW(count,96,L"%s  %d",al->copied?gl(GL_COPIED):gl(GL_COUNT),al->copied?al->copied:al->selected);
    int budget=span-34-alLabelWidth(d,ui.body,count);
    const int gap=5;
    int step=min(36,max(27,(budget+gap)/n-gap));
    int available=budget-(step+gap)*n;
    if(available<0){
        StringCchPrintfW(count,96,al->copied?L"✓  %d":L"%d",al->copied?al->copied:al->selected);
        budget=span-31-alLabelWidth(d,ui.body,count);
        step=min(35,(budget+gap)/n-gap);
        available=budget-(step+gap)*n;
    }
    int widths[12],total=0;
    for(int i=0;i<n;i++){
        widths[i]=step;
        if(i<n-2){
            int width=alLabelWidth(d,ui.body,alActionTitle(actions[i]))+41;
            if(width-step<=available){widths[i]=width;available-=width-step;}
        }
        total+=widths[i]+gap;
    }
    int x=r-total-3;
    textAt(d,l+14,y,x-l-20,48,count,ui.body,al->copied?ui.activePage:ui.fg,0);
    for(int i=0;i<n;i++){
        alFootButton(d,actions[i],x,y+8,widths[i],widths[i]>step,i==0);
        x+=widths[i]+gap;
    }
}
