#pragma once
// Appearance interchange runs on the tray STA. It uses the original strict
// codec and the same Settings instance as the native editor and capture UI.
static void pvLook(PVRequest *request){
    WCHAR out[LOOK_CAP+1]={0};
    int error=1;
    Settings next=cfg;
    if(request->b==3){
        for(int i=0;i<LOOK_TOTAL;i++){
            if(FAILED(StringCchCatW(out,ARRAYSIZE(out),lookKey(i)))||
               FAILED(StringCchCatW(out,ARRAYSIZE(out),L"\n")))goto done;
        }
        if(FAILED(StringCchCatW(out,ARRAYSIZE(out),L"FillOnly\nRaisedButtons\nBodyFontSHA256\nHeadingFontSHA256")))goto done;
        error=0;goto done;
    }
    if(request->b==4||request->b==5){
        LPCWSTR file=request->text;
        if(!*file||lstrlenW(file)>=MAX_PATH||PathIsRelativeW(file)||PathIsUNCW(file)||
            (lstrcmpiW(PathFindExtensionW(file),L".ttf")&&lstrcmpiW(PathFindExtensionW(file),L".otf")))goto done;
        if(request->b==4){
            WCHAR family[LF_FACESIZE],hash[65];int weight=0;BOOL italic=FALSE;
            HANDLE mem=shareyOpenFontFileEx(file,family,hash,&weight,&italic);
            if(!mem)goto done;
            RemoveFontMemResourceEx(mem);
            if(!safeFaceName(family)||!fontHashValid(hash))goto done;
            if(FAILED(StringCchPrintfW(out,ARRAYSIZE(out),L"%s\n%s\n%d\n%d",family,hash,weight,!!italic)))goto done;
        }else{
            int id=importLocalFace(file);
            if(!isLocalFace(id))goto done;
            LocalFace *face=&localFaces[id-FIRST_USER_FACE];
            if(FAILED(StringCchPrintfW(out,ARRAYSIZE(out),L"%s\n%s\n%d\n%d",face->family,face->hash,face->weight,!!face->italic)))goto done;
        }
        error=0;goto done;
    }
    if(request->b==1||request->b==2){
        char bytes[LOOK_CAP+1];int length=lstrlenW(request->text);
        if(length<=0||length>LOOK_CAP)goto done;
        for(int i=0;i<length;i++){if(request->text[i]>127)goto done;bytes[i]=(char)request->text[i];}
        if(!lookDecode(bytes,(size_t)length,&next))goto done;
        syncPaletteSide(&next);
        for(int i=0;i<2;i++){
            int role=fontRoles[i];int id=next.v[role];
            if(isLocalFace(id)&&!activateLocalFace(id))next.v[role]=meta[role].def;
        }
    }else if(request->b!=0)goto done;
    char encoded[LOOK_CAP+1];
    int length=lookEncode(&next,encoded,sizeof(encoded));
    if(length<=0||length>LOOK_CAP||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,encoded,length,out,LOOK_CAP))goto done;
    if(request->b==2){
        int pack=(int)(INT_PTR)request->handle-1;
        if(pack>=0&&pack!=2&&packBuiltinIndex(pack)<0)goto done;
        if(pack==2){
            WCHAR path[MAX_PATH];
            if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\Active.syi",dataDir)))goto done;
            DWORD a=GetFileAttributesW(path);
            if(a==INVALID_FILE_ATTRIBUTES||(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)))goto done;
        }
        if(!storePrefs(&next)){error=2;goto done;}
        if(pack>=0&&(pack!=ip.mode||pack==2)){
            WCHAR number[12];StringCchPrintfW(number,ARRAYSIZE(number),L"%d",pack);
            if(!savePackValue(L"UI",L"Mode",number)){storePrefs(&cfg);error=2;goto done;}
            refreshIcons();
        }
        cfg=next;releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);
        if(!shot.busy)quitIdle();
        pvConfig(0);
    }
    error=0;
done:
    if(request->b==1)releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);
    pvEmit(PV_LOOK_RESULT,request->a,error,error?L"":out);
}
