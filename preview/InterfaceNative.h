#pragma once
#define SY_M1_METRICS 1
#include <string.h>
#include <wchar.h>
#include "InterfaceRules.h"

// Read a saved M1 profile once per native window, never in the paint loop.
// No locale-dependent number conversion, no additional settings file.
typedef struct {int values[pvUI_count];} PreviewMetrics;
static inline int pvButtonRadius(const PreviewMetrics *ui,int width,int height,int fallback){
    int amount=ui->values[pvUI_buttonRound];
    if(!ui->values[pvUI_text]||amount<0)return fallback;
    int side=width<height?width:height;
    return side>0?MulDiv(side,amount,20000):0;
}
static PreviewMetrics pvInitialMetrics(void){
    PreviewMetrics result;
    for(int i=0;i<pvUI_count;i++)result.values[i]=pvRules[i].initial;
    return result;
}
static BOOL pvDecodeMetrics(char *text,PreviewMetrics *out){
    if(!strncmp(text,"\xef\xbb\xbf",3))text+=3;
    size_t n=strlen(pvTitle);
    if(strncmp(text,pvTitle,n))return FALSE;
    text+=n;
    if(*text=='\r')text++;
    if(*text!='\n')return FALSE;
    text++;
    n=strlen(pvPrefix);
    if(strncmp(text,pvPrefix,n))return FALSE;
    text+=n;
    text[strcspn(text,"\r\n")]=0;
    PreviewMetrics local;
    BOOL seen[pvUI_count]={0};
    for(int i=0;i<pvUI_count;i++)local.values[i]=pvRules[i].base;
    if(!strcmp(text,"default")){*out=local;return TRUE;}
    int count=0;
    for(;;){
        text+=strspn(text," \t");
        if(!*text)break;
        char *p=strchr(text,'=');
        if(!p||p==text)return FALSE;
        *p++=0;
        int i=0;
        while(i<pvUI_count&&strcmp(pvRules[i].key,text))i++;
        if(i==pvUI_count||seen[i])return FALSE;
        seen[i]=TRUE;
        int sign=*p=='-'?-1:1;
        if(*p=='-'||*p=='+')p++;
        if(*p<'0'||*p>'9')return FALSE;
        int value=0;
        while(*p>='0'&&*p<='9'){
            if(value>1000)return FALSE;
            value=value*10+(*p++-'0');
        }
        value*=100;
        if(*p=='.'){
            p++;
            for(int j=10;j>0&&*p>='0'&&*p<='9';j/=10)value+=(*p++-'0')*j;
        }
        if(*p&&*p!=' '&&*p!='\t')return FALSE;
        value*=sign;
        if(value<pvRules[i].low||value>pvRules[i].high||(value-pvRules[i].low)%pvRules[i].step)return FALSE;
        local.values[i]=value;count++;text=p;
    }
    if(!count)return FALSE;
    *out=local;return TRUE;
}
static PreviewMetrics pvReadMetrics(LPCWSTR iniPath){
    PreviewMetrics result=pvInitialMetrics();
    WCHAR file[MAX_PATH],name[]=L"interface-m1.txt";
    LPCWSTR sep=iniPath?wcsrchr(iniPath,L'\\'):NULL;
    if(!sep||sep-iniPath+1+(int)ARRAYSIZE(name)>MAX_PATH)return result;
    size_t count=sep-iniPath+1;
    memcpy(file,iniPath,count*sizeof(WCHAR));memcpy(file+count,name,sizeof(name));
    DWORD attr=GetFileAttributesW(file);
    if(attr==INVALID_FILE_ATTRIBUTES||(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)))return result;
    HANDLE f=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(f==INVALID_HANDLE_VALUE)return result;
    char buffer[8193];DWORD got=0;LARGE_INTEGER size;
    if(GetFileType(f)==FILE_TYPE_DISK&&GetFileSizeEx(f,&size)&&size.QuadPart>0&&size.QuadPart<=8192&&
       ReadFile(f,buffer,(DWORD)size.QuadPart,&got,NULL)&&got==size.QuadPart&&!memchr(buffer,0,got)){
        buffer[got]=0;pvDecodeMetrics(buffer,&result);
    }
    CloseHandle(f);return result;
}
static int pvFontPixels(const PreviewMetrics *ui,int pixels,int role){
    if(!ui->values[pvUI_text])return pixels;
    int px=MulDiv(pixels,ui->values[pvUI_text]*ui->values[role],10000*pvRules[role].base);
    return px<8?8:px;
}
