#include "quota.h"
int wmain(){
    W d=home+L"\\fixtures";CreateDirectoryW(d.c_str(),nullptr);
    W a=d+L"\\a.jsonl",b=d+L"\\b.jsonl";
    auto row=[](string t,int p,int w){return "{\"timestamp\":\"2026-12-21T"+t+"Z\",\"payload\":{\"rate_limits\":{\"limit_id\":\"codex\",\"primary\":{\"used_percent\":"+to_string(100-p)+"},\"secondary\":{\"used_percent\":"+to_string(100-w)+"}}}}\n";};
    auto write=[](W p,string s,bool append=false){
        auto f=_wfopen(p.c_str(),append?L"ab":L"wb");fwrite(s.data(),1,s.size(),f);fclose(f);
    };
    auto stale=[&](){Handle f(CreateFileW(b.c_str(),FILE_WRITE_ATTRIBUTES,7,nullptr,OPEN_EXISTING,0,nullptr));FILETIME t={0,30000000};SetFileTime(f,nullptr,nullptr,&t);};
    int n=0;
    auto check=[&](int p,int w){auto r=localRead(d);if(r.quota.five.pct!=p||r.quota.week.pct!=w)++n;};
    write(a,row("09:05:32.100",30,73));write(b,row("09:29:25.001",18,71));stale();check(18,71);
    write(b,row("09:29:25.011",17,70),true);stale();check(17,70);
    write(b,row("09:12:11.001",24,72),true);stale();check(17,70);
    string part=row("09:33:10.001",16,69);write(b,string(301000,'x')+"\n"+part.substr(0,40),true);check(17,70);
    write(b,part.substr(40),true);check(16,69);check(16,69);
    write(b,row("09:01:00.000",44,80));check(30,73);
    // In-place rewrite that grows the file: the resume point no longer follows '\n'.
    write(b," "+row("09:45:00.000",55,82)+"x\n");check(55,82);
    auto lv=parseLive("{\"method\":\"x\"}\n{\"id\":2,\"result\":{\"rateLimits\":{\"limitId\":\"codex\",\"primary\":{\"usedPercent\":17,\"resetsAt\":1798281068},\"secondary\":{\"usedPercent\":3,\"resetsAt\":null},\"planType\":\"plus\"}}}\n");
    if(!lv.live||lv.quota.five.pct!=83||lv.quota.week.pct!=97||lv.quota.week.reset||lv.plan!=L"Plus")++n;
    if(parseLive("{\"id\":2,\"error\":{\"code\":-1}}\n").ok()||parseLive("{\"id\":1,\"result\":{}}\n").ok())++n;
    auto t0=GetTickCount64();Reading live=liveRead();
    printf("live=%d/%d ok=%d err=%ls ms=%llu\n",live.quota.five.pct,live.quota.week.pct,live.ok(),live.error.c_str(),GetTickCount64()-t0);
    auto start=GetTickCount64();Reading real=localRead();auto mid=GetTickCount64();Reading repeat=localRead();
    printf("errors=%d real=%d/%d timestamp=%lld ms=%llu/%llu\n",n,real.quota.five.pct,real.quota.week.pct,real.stamp,mid-start,GetTickCount64()-mid);
    return n||!repeat.ok();
}