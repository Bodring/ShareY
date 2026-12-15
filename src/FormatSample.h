#pragma once
// A small photographic sample and the actual decoded export are owned only by
// this page. No thumbnail is written to disk and no monitor is accessed.
enum { SAMPLE_TIMER=735, SAMPLE_W=336, SAMPLE_H=144 };
typedef struct {
    DWORD bytes,jpeg,width,height;
    DWORD image[2][SAMPLE_W*SAMPLE_H];
} SampleOutput;
typedef struct {int fmt,quality,compression,threshold,scale,filter,copy;} SampleOptions;
static struct {
    SampleOptions wanted,running;
    HANDLE process,section;
    const SampleOutput *preview;
    ULONGLONG queued,started;
    BOOL failed,scheduled;
} sampleJob;
static void sampleDispose(void){
    if(sampleJob.section)CloseHandle(sampleJob.section);
    if(sampleJob.process)CloseHandle(sampleJob.process);
    sampleJob.process=NULL;sampleJob.section=NULL;
}
static void sampleLeave(void){
    if(mainWnd)KillTimer(mainWnd,SAMPLE_TIMER);
    if(sampleJob.preview)UnmapViewOfFile(sampleJob.preview);
    sampleDispose();ZeroMemory(&sampleJob,sizeof(sampleJob));
}
static BOOL sampleLaunch(SampleOptions opt){
    // Whitelist the single mapping handle. No inheritable tray, clipboard
    // or recorder handles are passed to the encoder.
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    HANDLE section=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(SampleOutput),NULL);
    if(!section)return FALSE;
    WCHAR cmd[MAX_PATH+180],workerPath[MAX_PATH];
    BOOL ok=SUCCEEDED(StringCchCopyW(workerPath,MAX_PATH,engine))&&PathRemoveFileSpecW(workerPath)&&
        PathAppendW(workerPath,L"GalleryWorker.exe")&&
        SUCCEEDED(StringCchPrintfW(cmd,ARRAYSIZE(cmd),L"\"%s\" --format-preview %llu %d %d %d %d %d %d %d",workerPath,
        (unsigned long long)(UINT_PTR)section,opt.fmt,opt.quality,opt.compression,opt.threshold,opt.scale,opt.filter,opt.copy));
    STARTUPINFOEXW si={0};si.StartupInfo.cb=sizeof(si);
    PROCESS_INFORMATION pi={0};SIZE_T size=0;
    InitializeProcThreadAttributeList(NULL,1,0,&size);
    si.lpAttributeList=HeapAlloc(GetProcessHeap(),0,size);
    if(ok&&si.lpAttributeList&&InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)){
        ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&section,sizeof(section),NULL,NULL)&&
           CreateProcessW(workerPath,cmd,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,
                          NULL,NULL,&si.StartupInfo,&pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }else ok=FALSE;
    if(si.lpAttributeList)HeapFree(GetProcessHeap(),0,si.lpAttributeList);
    if(!ok){CloseHandle(section);return FALSE;}
    SetHandleInformation(section,HANDLE_FLAG_INHERIT,0);
    CloseHandle(pi.hThread);
    sampleJob.section=section;sampleJob.process=pi.hProcess;
    sampleJob.running=opt;sampleJob.started=GetTickCount64();return TRUE;
}
static void sampleRedraw(void){
    if(!mainWnd||ui.tab!=6)return;
    HWND compare=GetDlgItem(mainWnd,FMT_COMPARE);
    if(compare)InvalidateRect(compare,NULL,FALSE);
    FormatRows p=formatRows();
    RECT area={u(ui.left+SAMPLE_W),u(p.sample),u(ui.right),u(p.sample+p.height)};
    InvalidateRect(mainWnd,&area,FALSE);
}
static void sampleQueue(void){
    if(!mainWnd||!ui.ready||ui.tab!=6)return;
    int f=ui.edit.v[FMT],scale=formatValue(EXPORT_SCALE);
    SampleOptions p={f,f?formatValue(QUALITY):100,f!=1?formatValue(COMPRESSION):1,
        f==2?formatValue(THRESHOLD):2048,scale,scale>100?ui.edit.v[EXPORT_FILTER]:0,
        f==0&&scale>100?ui.edit.v[COPY]:0};
    if(!memcmp(&p,&sampleJob.wanted,sizeof(p)))return;
    sampleJob.wanted=p;sampleJob.queued=GetTickCount64();sampleJob.failed=FALSE;
    // Keep the last complete view mapped until a replacement has passed validation.
    sampleJob.scheduled=SetTimer(mainWnd,SAMPLE_TIMER,sampleJob.process?45:170,NULL)!=0;
    sampleJob.failed=!sampleJob.scheduled;sampleRedraw();
}
static BOOL sampleTick(HWND w,WPARAM id){
    if(id!=SAMPLE_TIMER)return FALSE;
    if(ui.tab!=6||!sampleJob.scheduled){KillTimer(w,id);return TRUE;}
    ULONGLONG now=GetTickCount64();
    if(sampleJob.process){
        DWORD status=WaitForSingleObject(sampleJob.process,0);
        if(status==WAIT_TIMEOUT&&now-sampleJob.started<15000)return TRUE;
        DWORD code=1;
        BOOL done=status==WAIT_OBJECT_0&&GetExitCodeProcess(sampleJob.process,&code)&&!code;
        CloseHandle(sampleJob.process);sampleJob.process=NULL;
        if(!memcmp(&sampleJob.running,&sampleJob.wanted,sizeof(SampleOptions))){
            const SampleOutput *s=done?MapViewOfFile(sampleJob.section,FILE_MAP_READ,0,0,sizeof(SampleOutput)):NULL;
            sampleJob.failed=!s||!s->bytes||s->width<SAMPLE_W||s->height<SAMPLE_H||
                s->width>8*SAMPLE_W||s->height>8*SAMPLE_H||s->jpeg>1;
            if(sampleJob.failed){if(s)UnmapViewOfFile(s);}
            else{
                if(sampleJob.preview)UnmapViewOfFile(sampleJob.preview);
                sampleJob.preview=s;
            }
            sampleDispose();
            goto complete;
        }
        sampleDispose();
    }
    if(now-sampleJob.queued<160)return TRUE;
    if(sampleLaunch(sampleJob.wanted)&&SetTimer(w,id,45,NULL))return TRUE;
    sampleDispose();sampleJob.failed=TRUE;
complete:
    KillTimer(w,id);sampleJob.scheduled=FALSE;sampleRedraw();
    return TRUE;
}
static LPCWSTR sampleText(int index){
    static const LPCWSTR words[][LANG_COUNT]={
        {L"Фото до и после сохранения. Передвигайте разделитель стрелками влево и вправо.",
         L"Photo before and after saving. Move the divider with Left and Right.",
         L"Foto vor und nach dem Speichern. Trennlinie mit den Pfeiltasten bewegen.",
         L"Foto antes y después de guardar. Usa las flechas izquierda y derecha.",
         L"Photo avant et après l’enregistrement. Déplacez le séparateur avec les flèches.",
         L"保存前后的照片。使用左右方向键移动分隔线。"},
        {L"Размер примера",L"Sample file size",L"Größe der Beispieldatei",L"Tamaño del ejemplo",L"Taille de l’exemple",L"示例文件大小"},
        {L"Расчёт размера…",L"Encoding…",L"Berechnung…",L"Calculando…",L"Calcul en cours…",L"计算中…"},
        {L"Пример недоступен",L"Sample unavailable",L"Vorschau nicht verfügbar",L"Ejemplo no disponible",L"Aperçu indisponible",L"示例不可用"}
    };
    return words[index][currentLanguage];
}
static void samplePaint(HDC dc,int y){
    sampleQueue();
    int x=ui.left+SAMPLE_W+24,space=ui.right-x;
    int top=y+(sampleHeight()-(sampleHeight()>=120?106:78))/2;
    const SampleOutput *s=sampleJob.preview;
    textAt(dc,x,top,space,21,sampleText(s&&sampleJob.scheduled?2:1),ui.small,ui.dim,0);
    if(!s||sampleJob.failed){
        textAt(dc,x,top+25,space,26,sampleText(sampleJob.failed?3:2),ui.body,ui.fg,0);
        return;
    }
    WCHAR value[92];
    WCHAR decimal=currentLanguage==1||currentLanguage==5?L'.':L',';
    DWORD hundredths=(s->bytes+5)/10;
    StringCchPrintfW(value,92,L"%s   ·   %lu%c%02lu %s",s->jpeg?L"JPEG":L"PNG",
                     hundredths/100,decimal,hundredths%100,exportLabels[currentLanguage].kb);
    textAt(dc,x,top+23,space,27,value,ui.heading,ui.fg,0);
    StringCchPrintfW(value,92,L"%d × %d   →   %lu × %lu %s",SAMPLE_W,SAMPLE_H,s->width,s->height,currentLanguage?L"px":L"пкс");
    textAt(dc,x,top+54,space,23,value,ui.small,ui.dim,0);
    if(sampleHeight()>=120){
        static const LPCWSTR notes[][LANG_COUNT]={
            {L"PNG сжимает без потерь",L"Lossless PNG encoding",L"Verlustfreies PNG",L"PNG sin pérdidas",L"PNG sans perte",L"PNG 无损编码"},
            {L"Ниже качество — меньше файл",L"Lower quality reduces file size",L"Weniger Qualität spart Platz",L"Calidad menor, archivo menor",L"Qualité réduite, fichier plus petit",L"降低质量可以缩小文件"}
        };
        textAt(dc,x,top+82,space,22,notes[s->jpeg][currentLanguage],ui.small,ui.dim,0);
    }
}
