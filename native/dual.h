#pragma once
#include <shobjidl.h>
constexpr wchar_t chatId[]=L"OpenAI.Codex_2p2nqsd0c76g0!App";
// Use the registered application ID so Store updates can move the installation.
bool launchChat(){
    const CLSID clsid={0x45ba127d,0x10a8,0x46ea,{0x8a,0xb7,0x56,0xea,0x90,0x78,0x94,0x3c}};
    const IID iid={0x2e941141,0x7f97,0x4756,{0xba,0x1d,0x9d,0xec,0xde,0x89,0x4a,0x3d}};
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(hr))return false;
    IApplicationActivationManager* a=nullptr;
    hr=CoCreateInstance(clsid,nullptr,CLSCTX_LOCAL_SERVER,iid,(void**)&a);
    if(SUCCEEDED(hr)){
        CoAllowSetForegroundWindow(a,nullptr);
        DWORD process=0;
        hr=a->ActivateApplication(chatId,nullptr,AO_NONE,&process);
        a->Release();
    }
    CoUninitialize();
    if(SUCCEEDED(hr))return true;
    W uri=W(L"shell:AppsFolder\\")+chatId;
    return (INT_PTR)ShellExecuteW(nullptr,L"open",uri.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32;
}
unsigned identify(const W& path){
    if(!_wcsicmp(path.c_str(),agyApp.c_str()))return 1;
    const wchar_t suffix[]=LR"(__2p2nqsd0c76g0\app\ChatGPT.exe)";
    if(path.size()>=_countof(suffix) &&
        !_wcsicmp(path.c_str()+path.size()-_countof(suffix)+1,suffix) &&
        path.find(L"\\OpenAI.Codex_")!=W::npos)return 2;
    return 0;
}
// Minimized windows stay visible to EnumWindows. Tray-only helpers do not count.
BOOL CALLBACK matchWindow(HWND h,LPARAM data){
    if(!IsWindowVisible(h)||(GetWindowLongW(h,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))return TRUE;
    wchar_t cname[80]={};GetClassNameW(h,cname,80);
    if(wcsncmp(cname,L"Chrome_WidgetWin_",17))return TRUE;
    DWORD id=0;GetWindowThreadProcessId(h,&id);
    Handle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,id));
    wchar_t name[2048];DWORD n=2048;
    if(p&&QueryFullProcessImageNameW(p,0,name,&n))
        *reinterpret_cast<unsigned*>(data)|=identify(name);
    return TRUE;
}
unsigned activeApps(){
    unsigned mask=0;
    if(!EnumWindows(matchWindow,(LPARAM)&mask))return 4;
    return mask;
}
bool running(){return activeApps()!=0;}
bool shouldClose(unsigned apps,ULONGLONG now){
    if(apps){seen=true;missingAt=0;return false;}
    if(!seen && now-startAt<=25000)return false;
    if(!missingAt)missingAt=now;
    return now-missingAt>=2200;
}