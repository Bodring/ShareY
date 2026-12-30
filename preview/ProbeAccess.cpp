// Only run from qa-access.ps1 against our synthetic gallery.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ole2.h>
#include <initguid.h>
#include <uiautomation.h>
#include <stdio.h>
#include <wchar.h>
#include <stdlib.h>
#define CHECK(call) do {HRESULT hr=(call);if(FAILED(hr)){printf("UIA line %d: %08lx\n",__LINE__,(long)hr);return 2;}}while(0)

int main(int argc,char** argv){
    if(argc!=3)return 1;
    HWND hwnd=(HWND)(uintptr_t)_strtoui64(argv[1],nullptr,10);
    DWORD pid=0;
    wchar_t title[64];
    if(!GetWindowThreadProcessId(hwnd,&pid)||pid!=strtoul(argv[2],nullptr,10)||
       !GetWindowTextW(hwnd,title,64)||wcscmp(title,L"ShareY"))return 1;
    CHECK(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
    IUIAutomation *client=nullptr;
    CHECK(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_IUIAutomation,(void**)&client));
    IUIAutomationElement *root=nullptr;
    CHECK(client->ElementFromHandle(hwnd,&root));
    IUIAutomationCondition *condition=nullptr;
    CHECK(client->CreateTrueCondition(&condition));
    IUIAutomationElementArray *children=nullptr;
    CHECK(root->FindAll(TreeScope_Descendants,condition,&children));
    int count=0,images=0,inputs=0,fixture=0;
    CHECK(children->get_Length(&count));
    if(count>500)return 1;
    for(int i=0;i<count;i++){
        IUIAutomationElement *child=nullptr;
        CHECK(children->GetElement(i,&child));
        CONTROLTYPEID type;
        CHECK(child->get_CurrentControlType(&type));
        BSTR name=nullptr;
        CHECK(child->get_CurrentName(&name));
        if(type==UIA_ListItemControlTypeId)images++;
        if(type==UIA_EditControlTypeId)inputs++;
        if(name&&wcscmp(name,L"Рассвет.jpg")==0)fixture++;
        SysFreeString(name);child->Release();
    }
    printf("Native UIA %d descendants, %d file items, %d fixture, %d edits\n",count,images,fixture,inputs);
    children->Release();condition->Release();root->Release();client->Release();CoUninitialize();
    return count>10&&fixture==1&&inputs==1?0:1;
}
