#pragma once
#include "quota.h"

using Color=uint32_t;
struct Dib {
    HDC dc=CreateCompatibleDC(nullptr); HBITMAP bmp=nullptr; HGDIOBJ prev=nullptr;
    int w=0,h=0; Color* px=nullptr;
    void clear(){if(bmp){SelectObject(dc,prev);DeleteObject(bmp);bmp=nullptr;}}
    ~Dib(){clear();DeleteDC(dc);}
    void size(int x,int y){
        if(w==x&&h==y&&bmp)return;
        clear();w=x;h=y;BITMAPINFO b={};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        b.bmiHeader.biWidth=x;b.bmiHeader.biHeight=-y;b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;
        bmp=CreateDIBSection(dc,&b,DIB_RGB_COLORS,(void**)&px,nullptr,0);prev=SelectObject(dc,bmp);
    }
};
inline Color mix(Color a,Color b,int n){
    return ((((a&0xff00ff)*(256-n)+(b&0xff00ff)*n)>>8)&0xff00ff)|
           ((((a&0xff00)*(256-n)+(b&0xff00)*n)>>8)&0xff00);
}
inline void over(Color& dst,Color rgb,int alpha){
    int a=alpha+(alpha>>7);
    dst=mix(dst,rgb,a)|((alpha+(((dst>>24)*(256-a))>>8))<<24);
}
struct Canvas {
    Dib surface,mask;double scale=1;
    int p(double n)const{return int(round(n*scale));}
    void begin(int dpi,int w,int h){
        scale=dpi/96.;surface.size(w,h);mask.size(p(480),p(88));GdiFlush();memset(surface.px,0,4*w*h);
    }
    template<class F> void area(double x,double y,double w,double h,F f){
        int l=max(0,p(x)-1),r=min(surface.w,p(x+w)+1),t=max(0,p(y)-1),b=min(surface.h,p(y+h)+1);
        for(int j=t;j<b;++j)for(int i=l;i<r;++i)f(surface.px[j*surface.w+i],(i+.5)/scale-x,(j+.5)/scale-y);
    }
    int aa(double d,int a){return int(clamp(.5-d*scale,0.,1.)*a+.5);}
    void rect(double x,double y,double w,double h,double rad,Color c,int a=255,Color end=0,bool vertical=false){
        if(w<=0||h<=0)return;
        rad=min({rad,w/2,h/2});
        area(x,y,w,h,[&](Color& dst,double u,double v){
            double dx=abs(u-w/2)-w/2+rad,dy=abs(v-h/2)-h/2+rad;
            double d=(dx>0&&dy>0?sqrt(dx*dx+dy*dy):max(dx,dy))-rad;
            int n=aa(d,a);if(n)over(dst,end?mix(c,end,int(256*clamp(vertical?v/h:u/w,0.,1.))):c,n);
        });
    }
    void dot(double x,double y,double r,Color c,int a=255){rect(x-r,y-r,2*r,2*r,r,c,a);}
    void line(double x,double y,double X,double Y,double weight,Color c){
        double r=weight/2,dx=X-x,dy=Y-y,l=min(x,X)-r,t=min(y,Y)-r;
        area(l,t,abs(dx)+weight,abs(dy)+weight,[&](Color& dst,double u,double v){
            u+=l-x;v+=t-y;double f=clamp((u*dx+v*dy)/(dx*dx+dy*dy),0.,1.);
            u-=dx*f;v-=dy*f;over(dst,c,aa(sqrt(u*u+v*v)-r,255));
        });
    }
    void arc(double x,double y,double r,double pen,Color c,double part=1,double start=0,Color end=0){
        if(part<=0)return;
        constexpr double tau=6.283185307;double R=r+pen/2;
        area(x-R,y-R,2*R,2*R,[&](Color& dst,double u,double v){
            u-=R;v-=R;int a=aa(abs(sqrt(u*u+v*v)-r)-pen/2,255);
            if(a && (part>=1||fmod(atan2(u,-v)/tau+2-start,1.)<=part))
                over(dst,end?mix(c,end,int(256*clamp((v+R)/(2*R),0.,1.))):c,a);
        });
        if(part<1)for(double t:{start,start+part})dot(x+r*sin(t*tau),y-r*cos(t*tau),pen/2,end?mix(c,end,int(128*(1-cos(t*tau)))):c);
    }
    // Rasterise each run at monitor resolution. Composite coverage directly into premultiplied BGRA.
    enum Face{CN,Latin,Strong,Body};
    W fontName;
    int text(W s,int x,int y,int size,Color color,Face face=CN,int align=0,int limit=0){
        if(s.empty())return 0;
        HDC d=mask.dc;HFONT font=nullptr;HGDIOBJ old=nullptr;SIZE z={};
        for(;;){
            bool zh=face==CN||face==Body;
            const wchar_t *family=zh?(face==CN?L"Noto Sans SC Medium":L"Noto Sans SC"):(face==Strong?L"Segoe UI":L"Segoe UI Semibold");
            auto make=[&](const wchar_t *name){return CreateFontW(-p(size*2),0,0,0,face==Strong?700:face==CN?500:face==Body?400:600,
                FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,name);};
            font=make(family);old=SelectObject(d,font);
            if(zh){
                wchar_t actual[64]={};GetTextFaceW(d,64,actual);
                if(!wcsstr(actual,L"Noto Sans SC")){
                    SelectObject(d,old);DeleteObject(font);font=make(L"Microsoft YaHei UI");SelectObject(d,font);GetTextFaceW(d,64,actual);
                }
                if(face==CN)fontName=actual;
            }
            GetTextExtentPoint32W(d,s.c_str(),(int)s.size(),&z);
            if(!limit||z.cx<=p(limit*2)||size<=11)break;
            SelectObject(d,old);DeleteObject(font);--size;
        }
        int w=min(mask.w,int(z.cx)+9)&~1,h=min(mask.h,int(z.cy)+6)&~1;
        RECT clip{0,0,w,h};SetTextColor(d,0xffffff);SetBkColor(d,0);
        ExtTextOutW(d,4,2,ETO_OPAQUE|ETO_CLIPPED,&clip,s.data(),(UINT)s.size(),nullptr);
        GdiFlush();SelectObject(d,old);DeleteObject(font);
        int left=p(x)-2-(align==1?z.cx/2:align==2?z.cx/4:0);
        int top=p(y)-int(round(z.cy/4.))-1;
        for(int j=0;j<h/2;++j)for(int i=0;i<w/2;++i){
            auto q=mask.px+2*(j*mask.w+i);
            int a=((q[0]&255)+(q[1]&255)+(q[mask.w]&255)+(q[mask.w+1]&255)+2)/4;
            if(a&&left+i>=0&&left+i<surface.w&&top+j>=0&&top+j<surface.h)
                over(surface.px[(top+j)*surface.w+left+i],color,a);
        }
        return int(ceil(z.cx/(2*scale)));
    }
};
constexpr int Wide=548,Tall=314,Compact=314,Short=52,Strip=402,Thin=38;
enum Action {None,Expand,Mode,Theme,ChangeGroup,Refresh,ChooseGemini,ChooseOthers,Top,Lock,Reset,Visible,Exit,AsPill,AsStrip};
struct View:Canvas{
    bool dark=false,strip=false,expanded=true,others=false,glass=true;
    Reading agy,gpt;int hover=None;bool busy[3]={};
    Color ink,secondary,track,green,blue,accent;
    i64 now=0;
    int width()const{return strip?Strip:expanded?Wide:Compact;}
    int height()const{return strip?Thin:expanded?Tall:Short;}
    int hit(int x,int y)const{
        if(strip)return Mode;
        if(!expanded)return x>=Compact-43?Mode:Expand;
        if(y<56)return x>=496?Expand:x>=454?Theme:x>=412?Mode:Expand;
        if(x>=140&&x<=260&&y<105)return ChangeGroup;
        if(y>=Tall-44&&x>=Wide-100)return Refresh;
        return None;
    }
    W pct(int v){return v<0?L"—":to_wstring(v)+L"%";}
    Color warn(int v,Color def){
        if(v<0||v>35)return def;
        return v<=20?(dark?0xff8798:0xc51b44):(dark?0xffc255:0xa85400);
    }
    void chevron(int x,int y,bool up,Color c,int w=5){
        int d=up?2:-2;line(x-w,y+d,x,y-d,1.9,c);line(x,y-d,x+w,y+d,1.9,c);
    }
    void icon(int x,int y,int op){
        Color c=hover==op?accent:secondary;
        if(hover==op)rect(x-16,y-16,32,32,10,c,26);
        if(op==Mode){
            rect(x-9,y-7,18,14,4,c);rect(x-7.3,y-5.3,14.6,10.6,2.6,dark?0x303845:0xf1f6fa);
            line(x-4,y+(strip?0:2.4),x+4,y+(strip?0:2.4),strip?4:2.1,c);
        }else if(op==Theme){
            arc(x,y,7.8,1.8,c);
            area(x-7,y-7,7,14,[&](Color& d,double a,double b){if(a<7)over(d,c,aa(sqrt((a-7)*(a-7)+(b-7)*(b-7))-6,255));});
        }else chevron(x,y,true,c,6);
    }
    void logo(int x,int y,bool isA){
        if(isA){
            area(x-11,y-11,22,22,[&](Color& d,double a,double b){
                double u=11-abs(a-11),v=11-abs(b-11);
                over(d,mix(0x14bad6,green,int(clamp(b/22,0.,1.)*256)),aa(10.9-sqrt(u*u+v*v),255));
            });
        }else{arc(x,y,8,2.6,blue,1,0,0x7661ff);dot(x,y,3,blue);}
    }
    void summary(int x,int y,bool a,int n){
        Color c=a?green:blue;
        arc(x,y,11.5,3.5,dark?0x526079:0xb7c5d6);
        arc(x,y,11.5,3.5,warn(n,c),max(n,0)/100.,0,warn(n,a?0x15c4b3:0x8566ff));
        text(a?L"AGY":L"GPT",x+22,y,15,secondary,Latin);
        text(pct(n),x+60,y-1,20,warn(n,ink),Strong);
    }
    void meter(int x,int y,bool a,bool week,Bucket b){
        int v=b.pct;
        text(week?L"每周剩余":L"5 小时剩余",x,y,16,ink);
        text(pct(v),x+222,y-1,22,warn(v,ink),Strong,1);
        rect(x,y+19,222,9,4.5,track);
        if(v>0){
            Color start=a?(week?0x05999d:0x08ab80):(week?0x5864f6:0x168ff7);
            Color end=a?(week?0x38d4bf:0x34d696):(week?0x9c73fa:0x5b74ff);
            if(v<=35){start=v<=20?0xeb315e:0xf18118;end=v<=20?0xff8183:0xffc446;}
            rect(x,y+19,max(3.,222.*v/100.),9,4.5,start,255,end);
        }
        int cy=y+46;arc(x+7,cy,6,1.35,secondary);
        line(x+7,cy-3,x+7,cy,1.35,secondary);line(x+7,cy,x+9.4,cy+1.5,1.35,secondary);
        text(countdown(b,now),x+20,cy,14,secondary,CN,0,202);
    }
    void card(int x,bool a,PairQ q){
        rect(x,57,256,214,18,0xffffff,dark?43:122);
        rect(x+1,58,254,212,17,dark?0x313846:0xffffff,dark?248:201,dark?0x212736:0xf1f6fb,true);
        logo(x+26,82,a);
        text(a?L"Antigravity":L"ChatGPT",x+43,81,(a&&others)?17:18,ink,Strong);
        int right=x+240;
        W badge=a?(others?L"Claude / GPT":L"Gemini"):gpt.plan;
        int bw=a?(others?99:80):max(54,min(106,18+(int)badge.size()*8));
        Color color=a?(dark?0x69efc9:0x006f58):accent;
        rect(right-bw,69,bw,26,10,a?green:blue,hover==ChangeGroup&&a?60:dark?43:27);
        text(badge,right-bw/2-(a?6:0),81,14,color,Latin,2,bw-(a?23:12));
        if(a)chevron(right-12,82,false,color,3);
        meter(x+17,121,a,false,q.five);meter(x+17,200,a,true,q.week);
    }
    void draw(int dpi,int w,int h){
        begin(dpi,w,h);now=time(nullptr);
        ink=dark?0xf7faff:0x101d34;secondary=dark?0xc7d3e6:0x41526c;track=dark?0x4a5568:0xdce4ee;
        green=dark?0x32deb0:0x00aa80;blue=dark?0x54baff:0x128df4;accent=dark?0x92c7ff:0x1559b1;
        PairQ a=others?agy.shared:agy.quota,b=gpt.quota;
        b.five=b.five.at(now);b.week=b.week.at(now);
        int Wd=width(),Ht=height();
        double r=strip?11:expanded?18:26;
        area(0,0,Wd,Ht,[&](Color& d,double u,double v){
            double dx=abs(u-Wd*.5)-Wd*.5+r,dy=abs(v-Ht*.5)-Ht*.5+r;
            double dist=(dx>0&&dy>0?sqrt(dx*dx+dy*dy):max(dx,dy))-r;
            over(d,dark?0x8192a9:0xffffff,aa(abs(dist+.75)-.75,dark?128:168));
        });
        rect(1,1,Wd-2,Ht-2,r-1,dark?0x172132:0xe7f3ff,glass?(dark?162:114):255,dark?0x10121d:0xfff5fe,true);
        // Fade to the glass tint before the native backdrop ends.
        area(0,0,Wd,Ht,[&](Color& d,double u,double v){
            double side=min(u,Wd-u),vert=min(v,Ht-v);
            double f=clamp(min((side-r-1)/18.,(vert-2.5)/6.),0.,1.);
            double dx=max(0.,r-side),dy=max(0.,r-vert);
            int a=aa(sqrt(dx*dx+dy*dy)-r,255);
            if(!a){d=0;return;}
            int opacity=d>>24;
            int extra=int((255-opacity)*(1-f*f*(3-2*f)));
            Color tint=mix(dark?0x283346:0xe1eaf5,dark?0x1b2030:0xf0eaf3,int(256*clamp(v/Ht,0.,1.)));
            Color rgb=(d&0xffffff)+mix(0,tint,extra+(extra>>7));
            d=mix(0,rgb,a+(a>>7))|(Color(((opacity+extra)*(a+(a>>7)))>>8)<<24);
        });
        if(strip){
            for(int i=0;i<2;++i){
                int x=15+i*177;auto q=i?b:a;
                dot(x+2,19,4.6,warn(q.five.pct,i?blue:green));
                text(i?L"GPT":L"AGY",x+14,18,14,secondary,Latin);
                text(pct(q.five.pct),x+49,18,17,warn(q.five.pct,ink),Strong);
                text(L"周 "+pct(q.week.pct),x+155,19,14,warn(q.week.pct,secondary),CN,1);
            }
            rect(181,10,1,18,0,secondary,80);icon(377,19,Mode);return;
        }
        int x=expanded?32:27,y=expanded?28:26;
        summary(x,y,true,a.five.pct);summary(x+139,y,false,b.five.pct);
        rect(x+117,y-10,1,20,0,secondary,86);
        if(!expanded){icon(290,y,Mode);return;}
        icon(432,28,Mode);icon(474,28,Theme);icon(516,28,Expand);
        card(12,true,a);card(280,false,b);
        for(int i=0;i<2;++i){
            int sx=22+176*i;
            auto& q=i?gpt:agy;
            W label=i&&!q.live?L"本地记录 ":L"官方查询 ";
            i64 now=time(nullptr);bool old=stale(q.stamp,now);
            if(old)label=L"旧数据 ";
            dot(sx,292,4,!q.error.empty()||old?0xf69432:i?blue:green);
            text(busy[i]?(i?L"正在读取日志…":L"正在查询额度…"):!q.error.empty()?q.error:label+stampText(q.stamp,now),sx+12,292,14,secondary,CN,0,157);
        }
        Color c=hover==Refresh?accent:ink;
        if(hover==Refresh)rect(456,276,80,31,12,accent,24);
        arc(476,292,6.6,1.7,c,.85,.25);line(481,281.9,481,287,1.7,c);line(481,287,476,287,1.7,c);
        text(L"刷新",492,292,15,c);
    }
};