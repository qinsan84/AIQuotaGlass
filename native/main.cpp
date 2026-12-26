#include "config.h"
extern "C" WINUSERAPI UINT WINAPI GetDpiForWindow(HWND);
extern "C" WINUSERAPI UINT WINAPI GetDpiForSystem();
constexpr wchar_t cls[]=L"AIQuotaGlass.Native.2";
constexpr UINT OnTray=WM_APP+1,Result=WM_APP+2,Wake=WM_APP+3;
const UINT taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
HWND wnd,tip;
Config app;
UINT dpi;
bool follow=false,seen=false,down=false,drag=false,placing=false;
ULONGLONG startAt=0,missingAt=0;
POINT origin,anchor;
int pressed=None;
NOTIFYICONDATAW tray={};
HANDLE workers[3]={};
Reading answer[3];
W tipText;
#include "dual.h"
void bindApp(bool enable){
    follow=enable;seen=false;missingAt=0;startAt=GetTickCount64();
    if(follow)SetTimer(wnd,4,2500,nullptr);else KillTimer(wnd,4);
}
void trayInfo(bool add=false){
    if(add){
        tray.cbSize=sizeof(tray);tray.hWnd=wnd;tray.uID=1;
        tray.uCallbackMessage=OnTray;tray.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(7));
        if(!tray.hIcon)tray.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    }
    auto a=app.others?app.agy.shared:app.agy.quota;auto b=app.gpt.quota;
    W s=app.others?L"Antigravity · Claude / GPT  ":L"Antigravity · Gemini  ";
    s+=app.pct(a.five.pct)+L"  周 "+app.pct(a.week.pct)+L"\nChatGPT  "+
       app.pct(b.five.at(time(nullptr)).pct)+L"  周 "+app.pct(b.week.at(time(nullptr)).pct);
    if(stale(app.gpt.stamp,time(nullptr)))s+=L"  旧数据";
    if(!app.saved)s+=L"\n设置保存失败";
    tray.uFlags=NIF_TIP|NIF_ICON|NIF_MESSAGE;lstrcpynW(tray.szTip,s.c_str(),128);
    Shell_NotifyIconW(add?NIM_ADD:NIM_MODIFY,&tray);
}
void redraw(){
    InvalidateRect(wnd,nullptr,FALSE);
}
DWORD WINAPI readWorker(void* arg){
    int i=(int)(INT_PTR)arg;
    answer[i]=i==2?liveRead():i?localRead():officialRead();
    PostMessageW(wnd,Result,i,0);return 0;
}
void request(int i){
    if(app.busy[i])return;
    app.busy[i]=true;
    workers[i]=CreateThread(nullptr,0,readWorker,(void*)(INT_PTR)i,0,nullptr);
    if(!workers[i])app.busy[i]=false;
}
void update(int i){
    WaitForSingleObject(workers[i],INFINITE);CloseHandle(workers[i]);workers[i]=nullptr;
    app.busy[i]=false;
    if(i){
        // Log events and live answers describe the same account: newest wins.
        if(answer[i].ok()){if(later(answer[i],app.gpt))app.gpt=move(answer[i]);}
        else if(!app.gpt.ok())app.gpt.error=answer[i].error;
    }else if(answer[0].ok())app.agy=move(answer[0]);
    else app.agy.error=answer[0].error+(app.agy.ok()?L" · 旧值":L"");
    trayInfo();redraw();
}
// DWM fills its entire rectangular surface, even beyond a window region.
// Keep that surface inside the glass. The only visible edge is the alpha
// contour of the foreground, with no native frame or second corner radius.
HWND frost=nullptr;
LRESULT CALLBACK frostProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
        FillRect(dc,&ps.rcPaint,(HBRUSH)GetStockObject(BLACK_BRUSH));
        EndPaint(h,&ps);return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
int insetX(){return MulDiv(app.strip?11:app.expanded?18:26,dpi,96);}
void alignGlass(){
    if(!frost)return;
    RECT r;GetWindowRect(wnd,&r);
    int pad=insetX(),v=max(2,MulDiv(2,dpi,96));
    if(!IsWindowVisible(wnd)||r.right-r.left<=2*pad){ShowWindow(frost,SW_HIDE);return;}
    SetWindowPos(frost,wnd,r.left+pad,r.top+v,r.right-r.left-2*pad,r.bottom-r.top-2*v,
        SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER);
}
void acrylic(){
    if(!frost){
        WNDCLASSW c={};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=frostProc;
        c.lpszClassName=L"AIQuotaGlass.Inset";RegisterClassW(&c);
        frost=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,
            c.lpszClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,c.hInstance,nullptr);
        if(!frost){app.glass=false;return;}
        SetWindowLongPtrW(wnd,GWLP_HWNDPARENT,(LONG_PTR)frost);
        MARGINS m={-1,-1,-1,-1};DwmExtendFrameIntoClientArea(frost,&m);
        int corner=1,type=3;COLORREF color=0xfffffffe;
        DwmSetWindowAttribute(frost,33,&corner,sizeof corner);
        DwmSetWindowAttribute(frost,34,&color,sizeof color);
        app.glass=SUCCEEDED(DwmSetWindowAttribute(frost,38,&type,sizeof type));
    }
    BOOL dark=app.dark;DwmSetWindowAttribute(frost,20,&dark,sizeof dark);
    SetWindowPos(frost,app.top?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE);
    alignGlass();
}
RECT bounds(){RECT r={};GetWindowRect(wnd,&r);return r;}
RECT workArea(POINT p,bool full=false){
    MONITORINFO m={};m.cbSize=sizeof m;GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&m);
    return full?m.rcMonitor:m.rcWork;
}
int px(int v){return MulDiv(v,dpi,96);}
void shape(int,int){
    if(!(GetWindowLongW(wnd,GWL_EXSTYLE)&WS_EX_LAYERED))
        SetWindowLongW(wnd,GWL_EXSTYLE,GetWindowLongW(wnd,GWL_EXSTYLE)|WS_EX_LAYERED);
    acrylic();
}
void renderGlass(){
    RECT rc;GetClientRect(wnd,&rc);
    if(rc.right<2||rc.bottom<2)return;
    app.draw(dpi,rc.right,rc.bottom);
    POINT pt={};SIZE sz={rc.right,rc.bottom};
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    UpdateLayeredWindow(wnd,nullptr,nullptr,&sz,app.surface.dc,&pt,0,&blend,ULW_ALPHA);
}
void place(){
    if(placing)return;
    placing=true;
    auto& pos=app.pos[app.strip];POINT pt=pos;
    bool first=pt.x==Missing||pt.y==Missing;
    if(first)pt={0,0};
    RECT wa=workArea(pt);RECT limit=app.strip?workArea(pt,true):wa;
    int w=px(app.width()),h=px(app.height());
    if(first)pt={wa.right-w-px(18),app.strip?wa.bottom-h-px(5):wa.top+px(24)};
    // Only an explicit move/reset changes the saved anchor. Layout is reversible.
    if(first){
        pos=pt;
        if(!app.strip)app.anchorExpanded=app.expanded;
    }
    if(!app.strip && app.anchorExpanded!=app.expanded){
        int aw=px(app.anchorExpanded?Wide:Compact),ah=px(app.anchorExpanded?Tall:Short);
        if(pt.x+aw/2>(wa.left+wa.right)/2)pt.x+=aw-w;
        if(pt.y+ah/2>(wa.top+wa.bottom)/2)pt.y+=ah-h;
    }
    pt.x=clamp(pt.x,limit.left,max(limit.left,limit.right-w));
    pt.y=clamp(pt.y,limit.top,max(limit.top,limit.bottom-h));
    SetWindowPos(wnd,app.top?HWND_TOPMOST:HWND_NOTOPMOST,pt.x,pt.y,w,h,SWP_NOACTIVATE);
    shape(w,h);renderGlass();placing=false;
    UINT actual=GetDpiForWindow(wnd);
    if(actual&&actual!=dpi){dpi=actual;place();}
}
void toggle(){ShowWindow(wnd,IsWindowVisible(wnd)?SW_HIDE:SW_SHOWNOACTIVATE);}
void menu(bool group=false);
void command(int op){
    switch(op){
    case Expand:app.expanded=!app.expanded;place();break;
    case Mode:case AsStrip:case AsPill:
        app.strip=op==Mode?!app.strip:op==AsStrip;place();break;
    case Theme:app.dark=!app.dark;acrylic();break;
    case ChangeGroup:menu(true);return;
    case ChooseGemini:case ChooseOthers:app.others=op==ChooseOthers;break;
    case Top:app.top=!app.top;place();break;
    case Lock:app.lock=!app.lock;break;
    case Reset:app.pos[app.strip]={Missing,Missing};place();ShowWindow(wnd,SW_SHOWNOACTIVATE);break;
    case Refresh:request(0);request(1);request(2);redraw();return;
    case Visible:toggle();return;
    case Exit:DestroyWindow(wnd);return;
    default:return;
    }
    app.save();redraw();trayInfo();
}
void menu(bool group){
    HMENU m=CreatePopupMenu();
    auto add=[&](int id,const wchar_t* name,bool checked=false){AppendMenuW(m,id?MF_STRING|(checked?MF_CHECKED:0):MF_SEPARATOR,id,name);};
    if(!group){
        add(AsPill,L"双子胶囊",!app.strip);add(AsStrip,L"任务栏细条",app.strip);
        add(Theme,L"深色烟熏玻璃",app.dark);add(0,L"");
        add(Top,L"窗口置顶",app.top);add(Lock,L"锁定位置",app.lock);add(Reset,L"重置当前位置");add(0,L"");
    }
    AppendMenuW(m,MF_DISABLED,0,L"Antigravity 显示额度");
    add(ChooseGemini,L"Gemini",!app.others);add(ChooseOthers,L"Claude 与 GPT 共享额度",app.others);
    if(!group){
        add(0,L"");add(Refresh,L"立即刷新");add(Visible,IsWindowVisible(wnd)?L"隐藏悬浮窗":L"显示悬浮窗");
        add(Exit,L"退出小工具");
    }
    POINT p;GetCursorPos(&p);SetForegroundWindow(wnd);
    int op=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,wnd,nullptr);
    DestroyMenu(m);PostMessageW(wnd,WM_NULL,0,0);command(op);
}
void setHint(int op){
    W s;
    if(op==ChangeGroup)s=L"切换到 "+W(app.others?L"Gemini":L"Claude 与 GPT 共享额度");
    if(op==Mode)s=app.strip?L"切回双子胶囊":L"切换到任务栏细条";
    if(op==Expand)s=app.expanded?L"收起详情":L"展开详情";
    if(op==Theme)s=app.dark?L"切换到浅色玻璃":L"切换到深色玻璃";
    if(op==Refresh)s=L"刷新两端额度";
    if((app.strip||!app.expanded)&&op)s+=app.others?L" · 左侧为 Claude 与 GPT 共享额度":L" · 左侧为 Gemini 额度";
    if(s==tipText)return;
    tipText=s;
    TOOLINFOW ti={};ti.cbSize=sizeof ti;ti.hwnd=wnd;ti.uId=(UINT_PTR)wnd;
    ti.uFlags=TTF_IDISHWND|TTF_SUBCLASS;ti.lpszText=tipText.data();
    SendMessageW(tip,TTM_UPDATETIPTEXTW,0,(LPARAM)&ti);
}
void moveWindow(POINT p){
    int dx=p.x-origin.x,dy=p.y-origin.y;
    if(!drag&&abs(dx)+abs(dy)<px(5))return;
    drag=true;if(app.lock)return;
    RECT full=workArea(p,true),wa=workArea(p);
    RECT limit=app.strip?full:wa;
    int w=px(app.width()),h=px(app.height());
    LONG x=anchor.x+dx,y=anchor.y+dy;
    if(app.strip){
        int snap=px(12);
        if(abs(y+h-wa.bottom)<snap)y=wa.bottom-h-px(3);
        if(abs(y-wa.top)<snap)y=wa.top+px(3);
        if(abs(x-wa.left)<snap)x=wa.left+px(3);
        if(abs(x+w-wa.right)<snap)x=wa.right-w-px(3);
    }
    x=clamp(x,limit.left,max(limit.left,limit.right-w));y=clamp(y,limit.top,max(limit.top,limit.bottom-h));
    SetWindowPos(wnd,nullptr,x,y,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER);
}
LRESULT CALLBACK handler(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE)wnd=h;
    if(msg==taskbarCreated){trayInfo(true);return 0;}
    auto hit=[&](){return app.hit(MulDiv(short(LOWORD(lp)),96,dpi),MulDiv(short(HIWORD(lp)),96,dpi));};
    switch(msg){
    case WM_ERASEBKGND:return 1;
    case WM_WINDOWPOSCHANGED:{
        LRESULT res=DefWindowProcW(h,msg,wp,lp);
        if(!placing)alignGlass();
        return res;}
    case WM_PAINT:{
        PAINTSTRUCT ps;BeginPaint(h,&ps);EndPaint(h,&ps);
        if(GetWindowLongW(h,GWL_EXSTYLE)&WS_EX_LAYERED)renderGlass();
        return 0;}
    case WM_TIMER:
        if(wp==1)request(1);
        if(wp==2)request(0);
        if(wp==5)request(2);
        if(wp==3&&app.expanded&&!app.strip&&IsWindowVisible(h))redraw();
        if(wp==4&&follow){
            auto t=GetTickCount64();
            if(shouldClose(activeApps(),t))DestroyWindow(h);
        }
        return 0;
    case Result:if(wp<3&&workers[wp])update((int)wp);return 0;
    case Wake:if(wp)bindApp(true);ShowWindow(h,SW_SHOWNOACTIVATE);return 0;
    case WM_LBUTTONDOWN:{
        GetCursorPos(&origin);RECT r=bounds();anchor={r.left,r.top};
        down=true;pressed=hit();drag=false;SetCapture(h);return 0;}
    case WM_MOUSEMOVE:{
        if(down){POINT p;GetCursorPos(&p);moveWindow(p);return 0;}
        int op=hit();
        if(app.hover!=op){app.hover=op;setHint(op);redraw();}
        TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);
        SetCursor(LoadCursorW(nullptr,op?IDC_HAND:app.lock?IDC_ARROW:IDC_SIZEALL));return 0;}
    case WM_MOUSELEAVE:app.hover=None;setHint(None);redraw();return 0;
    case WM_LBUTTONUP:
        if(down){
            down=false;ReleaseCapture();
            if(drag&&!app.lock){RECT r=bounds();app.pos[app.strip]={r.left,r.top};if(!app.strip)app.anchorExpanded=app.expanded;app.save();}
            else if(!drag&&pressed==hit())command(pressed);
        }return 0;
    case WM_CAPTURECHANGED:down=false;return 0;
    case WM_RBUTTONUP:menu();return 0;
    case OnTray:
        if(lp==WM_RBUTTONUP)menu();else if(lp==WM_LBUTTONUP)toggle();return 0;
    case WM_DPICHANGED:{
        dpi=LOWORD(wp);
        if(!placing){if(down && drag && !app.lock){RECT& r=*(RECT*)lp;app.pos[app.strip]={r.left,r.top};if(!app.strip)app.anchorExpanded=app.expanded;}place();}
        return 0;}
    case WM_SETTINGCHANGE:case WM_DISPLAYCHANGE:if(tray.hWnd)place();return 0;
    case WM_DESTROY:
        if(frost){HWND bg=frost;frost=nullptr;SetWindowLongPtrW(wnd,GWLP_HWNDPARENT,0);DestroyWindow(bg);}
        SetEvent(done);Shell_NotifyIconW(NIM_DELETE,&tray);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
#ifdef TEST_GLASS
#include "tests/check.h"
#endif
int WINAPI wWinMain(HINSTANCE ins,HINSTANCE,LPWSTR,int){
    SetEnvironmentVariableW(L"TEMP",home.c_str());SetEnvironmentVariableW(L"TMP",home.c_str());
    dpi=GetDpiForSystem();app.load(dpi);
#ifdef TEST_GLASS
    if(wcsstr(GetCommandLineW(),L"--probe")){
        unsigned apps=activeApps();
        if(shouldClose(1,1000)||shouldClose(2,3500)||shouldClose(3,6000)||
           shouldClose(0,8500)||shouldClose(1,11000)||shouldClose(0,13500)||!shouldClose(0,16000))return 10;
        return apps;
    }
    if(wcsstr(GetCommandLineW(),L"--check"))return check();
#endif
    int n=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&n);
    bool link=false;
    for(int i=1;i<n;++i){
        if(!_wcsicmp(argv[i],L"--follow-agy")||!_wcsicmp(argv[i],L"--follow-apps"))link=true;
        if(!_wcsicmp(argv[i],L"--launch-chatgpt")){
            link=true;
            if(!launchChat())MessageBoxW(nullptr,L"无法打开 ChatGPT，请检查桌面应用。",L"AIQuotaGlass",MB_ICONWARNING);
        }
        if(!_wcsicmp(argv[i],L"--launch-agy")&&i+1<n){
            W path=argv[++i];
            if(!_wcsicmp(path.c_str(),agyApp.c_str())){
                W dir=path.substr(0,path.rfind(L'\\'));
                if((INT_PTR)ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,dir.c_str(),SW_SHOWNORMAL)<=32)
                    MessageBoxW(nullptr,L"无法启动 Antigravity，请检查安装位置。",L"AIQuotaGlass",MB_ICONWARNING);
            }
        }
    }
    LocalFree(argv);
#ifdef TEST_GLASS
    if(!app.strip)app.pos[0]={60,65};
    Handle one(CreateMutexW(nullptr,FALSE,L"Local\\AIQuotaGlass_CheckGlass_2"));
#else
    Handle one(CreateMutexW(nullptr,FALSE,L"Local\\AIQuotaGlass_SingleInstance_v1"));
#endif
    if(!one||GetLastError()==ERROR_ALREADY_EXISTS){
        HWND h=nullptr;
        for(int i=0;!h&&i<20;++i){h=FindWindowW(cls,nullptr);if(!h)Sleep(40);}
        if(h)PostMessageW(h,Wake,link,0);
        return 0;
    }
    INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_WIN95_CLASSES};InitCommonControlsEx(&ic);
    WNDCLASSW wc={};wc.hInstance=ins;wc.lpfnWndProc=handler;wc.lpszClassName=cls;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(ins,MAKEINTRESOURCEW(7));
    if(!RegisterClassW(&wc)||!CreateWindowExW(WS_EX_TOOLWINDOW,cls,L"AIQuotaGlass",WS_POPUP,0,0,1,1,nullptr,nullptr,ins,nullptr))return 1;
    tip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
        0,0,0,0,wnd,nullptr,ins,nullptr);
    TOOLINFOW ti={};ti.cbSize=sizeof ti;ti.hwnd=wnd;ti.uId=(UINT_PTR)wnd;ti.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
    ti.lpszText=tipText.data();SendMessageW(tip,TTM_ADDTOOLW,0,(LPARAM)&ti);
    place();trayInfo(true);bindApp(link);
    SetTimer(wnd,1,5000,nullptr);SetTimer(wnd,2,60000,nullptr);SetTimer(wnd,3,30000,nullptr);SetTimer(wnd,5,60000,nullptr);
    request(1);request(0);request(2);ShowWindow(wnd,SW_SHOWNOACTIVATE);
    MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    for(HANDLE t:workers)if(t){WaitForSingleObject(t,INFINITE);CloseHandle(t);}
    return 0;
}