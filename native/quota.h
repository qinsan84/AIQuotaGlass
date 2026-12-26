#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <tlhelp32.h>
#include <dwmapi.h>
#include <cstdint>
#include <algorithm>
#include <vector>
#include <map>
#include <string>
#include <string_view>
#include <cmath>
#include <ctime>
#include <cstdio>
#include <memory>

using namespace std;
using i64=long long;
using S=string_view;
using W=wstring;
struct Handle {
    HANDLE h;
    Handle(HANDLE v=nullptr):h(v){}
    Handle(const Handle&)=delete;
    void close(){if(*this) CloseHandle(h);h=nullptr;}
    ~Handle(){close();}
    operator HANDLE() const{return h;}
    explicit operator bool() const{return h && h!=INVALID_HANDLE_VALUE;}
};
W env(const wchar_t *name){
    wchar_t buf[4096]={};
    DWORD n=GetEnvironmentVariableW(name,buf,4096);
    return n && n<4096 ? buf:L"";
}
W baseDir(){
    wchar_t b[4096]={};GetModuleFileNameW(nullptr,b,4096);
    W p=b;return p.substr(0,p.rfind(L'\\'));
}
constexpr auto cli=LR"(E:\Gemini\CodexBridge\bin\agy.exe)";
const W home=baseDir();
const W agyApp=env(L"LOCALAPPDATA")+LR"(\Programs\antigravity\Antigravity.exe)";
const W sessions=env(L"USERPROFILE")+LR"(\.codex\sessions)";
Handle done(CreateEventW(nullptr,TRUE,FALSE,nullptr));
bool stopping(){return WaitForSingleObject(done,0)==WAIT_OBJECT_0;}

// Read JSON slices without building a DOM or retaining any message contents.
struct Json {
    S s;
    static void space(S& a){auto n=a.find_first_not_of(" \n\r\t");a.remove_prefix(min(n,a.size()));}
    static S take(S& a){
        space(a);if(a.empty())return {};
        size_t n=0; int depth=0; bool quoted=false;
        for(;n<a.size();++n){
            char c=a[n];
            if(quoted){
                if(c=='\\'){if(++n==a.size())return {};}
                else if(c=='"'){quoted=false;if(!depth){++n;break;}}
            }else if(c=='"')quoted=true;
            else if(c=='['||c=='{'){if(++depth>128)return {};}
            else if(c==']'||c=='}'){if(!depth)break;if(!--depth){++n;break;}}
            else if(!depth&&(c==','||c<=' '))break;
        }
        if(depth||quoted||!n)return {};
        S out=a.substr(0,n);a.remove_prefix(n);return out;
    }
    S str()const{return s.size()>=2 && s.front()=='"' && s.back()=='"' ? s.substr(1,s.size()-2):S{};}
    double num(double def=-1)const{
        if(s.empty()||s.size()>32)return def;
        char buf[34]={},*e=nullptr;memcpy(buf,s.data(),s.size());
        double v=strtod(buf,&e);return e==buf+s.size()&&isfinite(v)?v:def;
    }
    template<class F> void visit(F f)const{
        S a=s;space(a);if(a.size()<2)return;
        bool obj=a.front()=='{';if(!obj && a.front()!='[')return;
        a.remove_prefix(1);
        while(a.size()){
            S key;
            if(obj){key=Json{take(a)}.str();space(a);if(a.empty()||a.front()!=':')return;a.remove_prefix(1);}
            S v=take(a);if(v.empty()||!f(key,Json{v}))return;
            space(a);if(a.empty()||a.front()!=',')return;a.remove_prefix(1);
        }
    }
    Json operator[](S key) const{
        Json out{};visit([&](S k,Json v){if(k==key)out=v;return k!=key;});return out;
    }
};
i64 iso(S s){
    SYSTEMTIME t={};FILETIME ft;
    if(s.size()<20 || s.size()>40 || s.back()!='Z' || s[4]!='-' || s[7]!='-' || s[10]!='T' || s[13]!=':' || s[16]!=':')return 0;
    auto read=[&](size_t a,size_t n)->WORD{
        WORD v=0;for(size_t j=0;j<n;++j){auto c=s[a+j];if(c<'0'||c>'9')return 65535;v=10*v+(c-'0');}return v;
    };
    t.wYear=read(0,4);t.wMonth=read(5,2);t.wDay=read(8,2);
    t.wHour=read(11,2);t.wMinute=read(14,2);t.wSecond=read(17,2);
    if(!SystemTimeToFileTime(&t,&ft))return 0;
    return ((i64(ft.dwHighDateTime)<<32)+ft.dwLowDateTime)/10000000-11644473600LL;
}
struct Bucket{
    int pct=-1;
    i64 reset=0;
    Bucket at(i64 now)const{return pct>=0&&reset>0&&reset<=now ? Bucket{100,0}:*this;}
};
struct PairQ{Bucket five,week; bool valid()const{return five.pct>=0||week.pct>=0;}};
struct Reading{
    PairQ quota,shared;
    i64 stamp=0; int fraction=0;
    W plan=L"Codex",error;
    bool live=false; // true: answered by the Codex service, not a log event
    bool ok()const{return quota.valid()||shared.valid();}
};
W clockText(i64 sec){
    if(sec<=0)return L"--:--";
    time_t tt=sec;tm t={};localtime_s(&t,&tt);
    wchar_t buf[12];wcsftime(buf,12,L"%H:%M",&t);return buf;
}
// Older than 30 minutes: show the date and mark it, so stale values never look fresh.
bool stale(i64 sec,i64 now){return sec>0&&now-sec>1800;}
W stampText(i64 sec,i64 now){
    if(sec<=0)return L"--:--";
    time_t a=sec,b=now;tm t={},n={};localtime_s(&t,&a);localtime_s(&n,&b);
    bool today=t.tm_yday==n.tm_yday&&t.tm_year==n.tm_year;
    wchar_t buf[24];wcsftime(buf,24,today?L"%H:%M":L"%m-%d %H:%M",&t);
    return buf;
}
W countdown(Bucket b,i64 now){
    if(b.pct<0)return L"暂无数据";
    if(!b.reset)return b.pct==100?L"额度已满":L"重置时间未知";
    if(b.reset<=now)return L"等待更新";
    i64 m=(b.reset-now+59)/60;
    if(m>=1440)return to_wstring(m/1440)+L" 天 "+to_wstring(m/60%24)+L" 小时后重置";
    if(m>=60)return to_wstring(m/60)+L" 小时 "+(m%60<10?L"0":L"")+to_wstring(m%60)+L" 分后重置";
    return to_wstring(m)+L" 分钟后重置";
}
Reading parseAgy(S raw){
    Reading r;
    auto pos=raw.find('{');if(pos==S::npos)return r;
    raw.remove_prefix(pos);Json root{Json::take(raw)};
    root["command"]["data"]["groups"].visit([&](S,Json g){
        S name=g["name"].str();
        PairQ *p=name=="Gemini Models"?&r.quota:name=="Claude and GPT models"?&r.shared:nullptr;
        if(p)g["buckets"].visit([&](S,Json b){
            S w=b["window"].str();double n=b["remaining_fraction"].num();
            if(n>=0 && n<=1){
                Bucket value;value.pct=int(round(n*100));
                auto when=b["reset_time"].str();
                value.reset=iso(when);
                if(w=="5h")p->five=value;
                if(w=="weekly")p->week=value;
            }
            return true;
        });
        return true;
    });
    r.stamp=time(nullptr);return r;
}
Bucket usedBucket(Json b,S used,S reset){
    double n=b[used].num(),ts=b[reset].num();
    if(n<0||n>100)return Bucket{};
    return Bucket{int(round(100-n)),ts>0&&ts<32503680000.?i64(ts):0};
}
void planName(Reading& r,S plan){
    if(!plan.empty()&&plan.size()<18&&plan.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-")==S::npos){
        r.plan=W(plan.begin(),plan.end());r.plan[0]=towupper(r.plan[0]);
    }
}
Reading parseCodex(S line){
    Reading r;if(line.find("\"rate_limits\"")==S::npos)return r;
    Json obj{Json::take(line)};
    Json q=obj["payload"]["rate_limits"];if(q.s.empty())q=obj["rate_limits"];
    S id=q["limit_id"].str();if(!id.empty()&&id!="codex")return r;
    r.quota={usedBucket(q["primary"],"used_percent","resets_at"),usedBucket(q["secondary"],"used_percent","resets_at")};
    if(r.ok()){
        auto ts=obj["timestamp"].str();r.stamp=iso(ts);
        if(r.stamp && ts[19]=='.'){
            for(size_t i=20;i<29;++i){
                r.fraction*=10;
                if(i<ts.size()-1 && ts[i]>='0' && ts[i]<='9')r.fraction+=ts[i]-'0';
            }
        }
        planName(r,q["plan_type"].str());
    }
    return r;
}
// Reply of `codex app-server` to {"id":2,"method":"account/rateLimits/read"}.
Reading parseLive(S out){
    Reading r;
    auto pos=out.find("{\"id\":2,");if(pos==S::npos)return r;
    out.remove_prefix(pos);Json res=Json{Json::take(out)}["result"];
    Json q=res["rateLimitsByLimitId"]["codex"];if(q.s.empty())q=res["rateLimits"];
    S id=q["limitId"].str();if(!id.empty()&&id!="codex")return r;
    r.quota={usedBucket(q["primary"],"usedPercent","resetsAt"),usedBucket(q["secondary"],"usedPercent","resetsAt")};
    if(r.ok()){r.stamp=time(nullptr);r.live=true;planName(r,q["planType"].str());}
    return r;
}
struct Log{W path;};
void listLogs(const W& dir,vector<Log>& files,int depth=0){
    WIN32_FIND_DATAW d={};if(depth>16||stopping())return;
    HANDLE f=FindFirstFileExW((dir+L"\\*").c_str(),FindExInfoBasic,&d,FindExSearchNameMatch,nullptr,0);
    if(f==INVALID_HANDLE_VALUE)return;
    do{
        if(d.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)continue;
        W name=d.cFileName;
        if(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
            if(name!=L"."&&name!=L"..")listLogs(dir+L"\\"+name,files,depth+1);
        }else if(name.size()>6&&name.substr(name.size()-6)==L".jsonl"){
            files.push_back({dir+L"\\"+name});
        }
    }while(FindNextFileW(f,&d));
    FindClose(f);
}
// The directory entry can lag behind writers for hours. Inspect every open
// file's actual length, and compare the event timestamps, never file times.
struct Cursor {
    DWORD volume=0,hi=0,lo=0;
    FILETIME written{};
    i64 length=-1,offset=0;
    Reading newest;
    bool seen=false;
};
bool later(const Reading& a,const Reading& b){
    return a.ok() && (!b.ok() || a.stamp>b.stamp || (a.stamp==b.stamp && a.fraction>=b.fraction));
}
bool readLog(const W& path,Cursor& c){
    Handle h(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                         nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
    BY_HANDLE_FILE_INFORMATION fi={};LARGE_INTEGER end;
    if(!h||!GetFileInformationByHandle(h,&fi)||!GetFileSizeEx(h,&end))return false;
    bool same=c.length>=0 && c.volume==fi.dwVolumeSerialNumber &&
              c.hi==fi.nFileIndexHigh && c.lo==fi.nFileIndexLow;
    if(same && end.QuadPart==c.length && CompareFileTime(&c.written,&fi.ftLastWriteTime)==0)return true;
    // A grown file is only an append if the resume point still follows a line break.
    if(same && end.QuadPart>c.length && c.offset>0){
        LARGE_INTEGER at;at.QuadPart=c.offset-1;char ch=0;DWORD got=0;
        if(!SetFilePointerEx(h,at,nullptr,FILE_BEGIN)||!ReadFile(h,&ch,1,&got,nullptr)||got!=1||ch!='\n')same=false;
    }
    if(!same||end.QuadPart<=c.length){c.offset=0;c.newest={};}
    LARGE_INTEGER pos;pos.QuadPart=c.offset;
    if(!SetFilePointerEx(h,pos,nullptr,FILE_BEGIN))return false;
    // Only retain the latest quota and a byte offset. Never cache message text.
    string line;char buf[65536];bool skip=false;
    auto consume=[&](S record){
        auto r=parseCodex(record);
        if(r.stamp>0 && later(r,c.newest))c.newest=move(r);
    };
    while(pos.QuadPart<end.QuadPart){
        if(stopping())return false;
        DWORD want=(DWORD)min<i64>(sizeof buf,end.QuadPart-pos.QuadPart),got=0;
        if(!ReadFile(h,buf,want,&got,nullptr)||!got)return false;
        S block(buf,got);
        while(!block.empty()){
            size_t n=block.find('\n');S part=block.substr(0,n);
            if(line.size()+part.size()>262144)skip=true;
            if(!skip){
                if(line.empty()&&n!=S::npos)consume(part);
                else line.append(part.data(),part.size());
            }
            if(n==S::npos)break;
            if(!skip&&!line.empty())consume(line);
            line.clear();skip=false;block.remove_prefix(n+1);
            c.offset=pos.QuadPart+got-block.size();
        }
        pos.QuadPart+=got;
    }
    // Retry the final unterminated line on the next append.
    if(!skip&&!line.empty())consume(line);
    c.length=end.QuadPart;c.written=fi.ftLastWriteTime;c.volume=fi.dwVolumeSerialNumber;
    c.hi=fi.nFileIndexHigh;c.lo=fi.nFileIndexLow;
    return true;
}
#ifdef TEST_GLASS
Reading tailLog(const W& path){Cursor c;readLog(path,c);return c.newest;}
#endif
Reading localRead(const W& dir=sessions){
    static map<W,Cursor> cache; // single-flight local worker
    vector<Log> files;listLogs(dir,files);
    for(auto& it:cache)it.second.seen=false;
    Reading best;
    for(auto& f:files){
        if(stopping())break;
        Cursor& c=cache[f.path];c.seen=true;
        // A failed read keeps what it parsed; the next pass resumes from the offset.
        readLog(f.path,c);
        if(later(c.newest,best))best=c.newest;
    }
    for(auto it=cache.begin();it!=cache.end();){
        if(!it->second.seen)it=cache.erase(it);else ++it;
    }
    if(!best.ok())best.error=L"无本地额度";
    return best;
}

// No console, no shell. Only the child streams and NUL handles are inheritable.
// Returns 0 done, 1 cannot start, 2 timeout. `input` is written to stdin, which
// stays open until `enough(out)` holds; then the whole process tree is ended.
enum{ChildOk,ChildStart,ChildTimeout};
template<class F> int runChild(const W& exe,W cmd,S input,DWORD ms,string& out,F enough){
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    Handle rd,wr,ird,iwr,nul(CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr));
    if(!nul||!CreatePipe(&rd.h,&wr.h,&sa,0)||!SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0))return ChildStart;
    bool feed=!input.empty();
    if(feed&&(!CreatePipe(&ird.h,&iwr.h,&sa,0)||!SetHandleInformation(iwr,HANDLE_FLAG_INHERIT,0)))return ChildStart;
    // Tree-owning children run in a kill-on-close job, so no helper outlives the query.
    Handle job(feed?CreateJobObjectW(nullptr,nullptr):nullptr);
    if(feed){
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li={};
        li.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&li,sizeof li))return ChildStart;
    }
    STARTUPINFOW si={};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
    si.wShowWindow=SW_HIDE;si.hStdOutput=wr;si.hStdError=nul;si.hStdInput=feed?ird.h:nul.h;
    PROCESS_INFORMATION pi={};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|(feed?CREATE_SUSPENDED:0),nullptr,home.c_str(),&si,&pi))
        return ChildStart;
    Handle proc(pi.hProcess),th(pi.hThread);wr.close();nul.close();ird.close();
    if(feed){
        if(!AssignProcessToJobObject(job,proc)){TerminateProcess(proc,1);return ChildStart;}
        ResumeThread(th);DWORD put=0;
        WriteFile(iwr,input.data(),DWORD(input.size()),&put,nullptr);
    }
    ULONGLONG until=GetTickCount64()+ms;char buf[4096];
    for(;;){
        DWORD avail=0,got=0;
        if(stopping()||GetTickCount64()>=until||out.size()>1048576){
            TerminateProcess(proc,1);WaitForSingleObject(proc,500);return ChildTimeout;
        }
        if(PeekNamedPipe(rd,nullptr,0,nullptr,&avail,nullptr)&&avail){
            if(ReadFile(rd,buf,min<DWORD>(sizeof buf,avail),&got,nullptr))out.append(buf,got);
            if(enough(out)){
                iwr.close();if(WaitForSingleObject(proc,1500)!=WAIT_OBJECT_0)TerminateProcess(proc,0);
                return ChildOk; // job handle closes here and ends any remaining helpers
            }
        }else if(WaitForSingleObject(proc,0)==WAIT_OBJECT_0){
            if(PeekNamedPipe(rd,nullptr,0,nullptr,&avail,nullptr)&&avail)continue;
            return ChildOk;
        }else WaitForSingleObject(proc,60);
    }
}
Reading officialRead(){
    Reading failure;failure.error=L"官方查询失败";string out;
    int rc=runChild(cli,L"\""+W(cli)+L"\" usage --json",{},25000,out,[](const string&){return false;});
    if(rc==ChildStart)failure.error=L"无法启动 agy";
    if(rc==ChildTimeout)failure.error=L"官方查询超时";
    if(rc)return failure;
    auto q=parseAgy(out);return q.ok()?q:failure;
}
// The Store package moves on every update, so resolve its folder on each query.
W codexExe(){
    using Fam=LONG(WINAPI*)(PCWSTR,UINT32*,PWSTR*,UINT32*,WCHAR*);
    using Dir=LONG(WINAPI*)(PCWSTR,UINT32*,PWSTR);
    HMODULE k=GetModuleHandleW(L"kernel32.dll");
    auto fam=(Fam)(void*)GetProcAddress(k,"GetPackagesByPackageFamily");
    auto dir=(Dir)(void*)GetProcAddress(k,"GetPackagePathByFullName");
    if(!fam||!dir)return {};
    UINT32 count=0,len=0;
    if(fam(L"OpenAI.Codex_2p2nqsd0c76g0",&count,nullptr,&len,nullptr)!=ERROR_INSUFFICIENT_BUFFER||!count)return {};
    vector<PWSTR> names(count);vector<wchar_t> buf(len);
    if(fam(L"OpenAI.Codex_2p2nqsd0c76g0",&count,names.data(),&len,buf.data()))return {};
    for(UINT32 i=0;i<count;++i){
        wchar_t p[1024];UINT32 n=1024;
        if(dir(names[i],&n,p))continue;
        W exe=W(p)+LR"(\app\resources\codex.exe)";
        if(GetFileAttributesW(exe.c_str())!=INVALID_FILE_ATTRIBUTES)return exe;
    }
    return {};
}
// Ask the Codex service directly. Logs only change when Codex sends a request,
// so early resets or usage from other devices would otherwise stay invisible.
Reading liveRead(){
    Reading failure;failure.error=L"官方查询失败";
    W exe=codexExe();if(exe.empty()){failure.error=L"未找到 Codex";return failure;}
    string out;
    S input="{\"id\":1,\"method\":\"initialize\",\"params\":{\"clientInfo\":{\"name\":\"aiquotaglass\",\"version\":\"1.0\"}}}\n"
            "{\"method\":\"initialized\"}\n{\"id\":2,\"method\":\"account/rateLimits/read\"}\n";
    int rc=runChild(exe,L"\""+exe+L"\" app-server",input,20000,out,[](const string& s){
        auto p=s.find("{\"id\":2,");return p!=string::npos&&s.find('\n',p)!=string::npos;});
    if(rc==ChildStart)failure.error=L"无法启动 Codex";
    if(rc==ChildTimeout)failure.error=L"官方查询超时";
    if(rc)return failure;
    auto q=parseLive(out);return q.ok()?q:failure;
}