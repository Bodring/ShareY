#pragma once
// RCDATA remains valid for the EXE lifetime. The native UI thread owns
// both the indexed DIBs and the matching DeleteObject calls at shutdown.
static const BYTE *pvGlyphBytes;
static BOOL loadIcons(void){
    HRSRC data=FindResourceW(inst,MAKEINTRESOURCEW(102),RT_RCDATA);
    if(!data||SizeofResource(inst,data)!=ARRAYSIZE(icons)*32u*32u*4u)return FALSE;
    pvGlyphBytes=LockResource(LoadResource(inst,data));
    return pvGlyphBytes!=NULL;
}
static HBITMAP pvLegacyIcon(unsigned i){
    if(i>=ARRAYSIZE(icons)||!pvGlyphBytes)return NULL;
    if(icons[i])return icons[i];
    BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=32;
    info.bmiHeader.biHeight=-32;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    BYTE *v=NULL;
    HBITMAP icon=CreateDIBSection(NULL,&info,DIB_RGB_COLORS,(void**)&v,NULL,0);
    if(!icon||!v){if(icon)DeleteObject(icon);return NULL;}
    const BYTE *p=pvGlyphBytes+i*4096u;
    for(int j=0;j<1024;j++,p+=4,v+=4){
        for(int k=0;k<3;k++)v[k]=(BYTE)((p[2-k]*p[3]+127)/255);
        v[3]=p[3];
    }
    icons[i]=icon;
    return icon;
}
