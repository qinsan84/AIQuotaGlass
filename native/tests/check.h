void snap(const char* path,int dots){
    app.draw(dots,MulDiv(app.width(),dots,96),MulDiv(app.height(),dots,96));
    Dib& s=app.surface;
    BITMAPFILEHEADER f={};BITMAPINFOHEADER b={};
    b.biSize=40;b.biWidth=s.w;b.biHeight=-s.h;b.biPlanes=1;b.biBitCount=32;
    f.bfType=0x4d42;f.bfOffBits=54;f.bfSize=54+s.w*s.h*4;
    FILE *out=fopen(path,"wb");
    fwrite(&f,1,sizeof(f),out);fwrite(&b,1,40,out);
    for(int i=0;i<s.w*s.h;++i){
        Color c=s.px[i];int a=c>>24;
        Color back=mix(0x77c9f2,0xf4a4db,i%s.w*256/s.w);
        c+=mix(back,0,a+(a>>7));fwrite(&c,4,1,out);
    }
    fclose(out);
}
int check(){
    FILE* f=fopen("check.txt","w");
    int errs=0;
    auto test=[&](bool ok,const char *s){if(!ok){fprintf(f,"FAIL %s\n",s);++errs;}};
    auto testlog=R"({"timestamp":"2026-12-16T11:01:40.012Z","payload":{"rate_limits":{"limit_id":"codex","plan_type":"plus","primary":{"used_percent":76,"resets_at":100},"secondary":{"used_percent":0,"resets_at":1200}}}})";
    auto sample=parseCodex(testlog);
    test(sample.plan==L"Plus"&&sample.quota.five.at(10).pct==24&&sample.quota.five.at(100).pct==100&&sample.quota.week.pct==100,"quota");
    test(!parseCodex(R"({"rate_limits":{"primary":{"used_percent":1})").ok(),"partial");
    test(!parseCodex(R"({"rate_limits":{"limit_id":"other","primary":{"used_percent":12}}})").ok(),"unrelated limits");
    test(iso("2026-12-16T11:01:40.012Z")>0,"UTC");
    string tmp=string(32550,'x')+"\n"+testlog+"\n"+string(327680,'y')+"\n{\"incomplete\":";
    auto o=fopen("fixture.test","wb");fwrite(tmp.data(),1,tmp.size(),o);fclose(o);
    test(tailLog(L"fixture.test").quota.five.pct==24,"oversized lines");
    test(running(),"Antigravity process lookup");
    test(app.hit(210,82)==ChangeGroup && app.hit(513,290)==Refresh,"controls");
    app.gpt=localRead();app.agy=officialRead();
    test(app.gpt.ok()&&app.gpt.stamp>0,"live local");test(app.agy.quota.valid()&&app.agy.shared.valid(),"live CLI");
    test(iso("2026-12-22T05:33:24Z")>0,"iso");
    test(app.agy.quota.week.reset>0 && app.agy.shared.week.reset>0,"weekly timestamp");
    fprintf(f,"weekly %lld, shared %lld\n",app.agy.quota.week.reset,app.agy.shared.week.reset);
    app.strip=app.dark=app.others=false;app.expanded=true;
    snap("light.bmp",96);
    fprintf(f,"font=%ls  agy=%d/%d  shared=%d/%d  gpt=%d/%d\n",app.fontName.c_str(),app.agy.quota.five.pct,app.agy.quota.week.pct,app.agy.shared.five.pct,app.agy.shared.week.pct,app.gpt.quota.five.pct,app.gpt.quota.week.pct);
    app.dark=app.others=true;app.gpt.quota.five={9,time(nullptr)+86395};app.gpt.quota.week.pct=33;
    snap("dark.bmp",120);app.expanded=false;snap("pill.bmp",96);app.strip=true;snap("strip.bmp",96);
    fprintf(f,"errors=%d\n",errs);fclose(f);return errs;
}