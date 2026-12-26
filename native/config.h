#pragma once
#include "paint.h"
constexpr int Missing=-100000;
struct Config:View{
    bool top=true,lock=false,anchorExpanded=false;
    POINT pos[2]={{Missing,Missing},{Missing,Missing}};
    const W file=home+L"\\settings.json";
    bool saved=true;
    void load(int dpi){
        Handle f(CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
        char buf[8192];DWORD n=0;
        if(!f||!ReadFile(f,buf,sizeof(buf),&n,nullptr))return;
        S raw(buf,n);if(raw.substr(0,3)=="\xef\xbb\xbf")raw.remove_prefix(3);
        Json j{Json::take(raw)};
        strip=j["Mode"].str()=="strip";expanded=j["CapsuleExpanded"].s!="false";
        anchorExpanded=j["AnchorExpanded"].s.empty()?expanded:j["AnchorExpanded"].s=="true";
        dark=j["DarkGlass"].s=="true";others=j["SharedModels"].s=="true";
        lock=j["LockDrag"].s=="true";top=j["Topmost"].s!="false";
        auto coord=[&](S name)->LONG{double v=j[name].num(Missing);
            return abs(v)>90000?Missing:lround(v*(j["PhysicalPixels"].s=="true"?1.:dpi/96.));};
        pos[0]={coord("CapsuleLeft"),coord("CapsuleTop")};pos[1]={coord("StripLeft"),coord("StripTop")};
    }
    bool write(){
        auto b=[](bool v){return v?"true":"false";};
        auto c=[](LONG n){return n==Missing?string("null"):to_string(n);};
        char buf[1024];
        int len=snprintf(buf,sizeof buf,R"({
  "Mode":"%s", "DarkGlass":%s, "Topmost":%s, "LockDrag":%s,
  "CapsuleExpanded":%s, "AnchorExpanded":%s, "SharedModels":%s, "PhysicalPixels":true,
  "CapsuleLeft":%s, "CapsuleTop":%s, "StripLeft":%s, "StripTop":%s,
  "AgyCliPath":"E:\\Gemini\\CodexBridge\\bin\\agy.exe"
})",strip?"strip":"capsule",b(dark),b(top),b(lock),b(expanded),b(anchorExpanded),b(others),
            c(pos[0].x).c_str(),c(pos[0].y).c_str(),c(pos[1].x).c_str(),c(pos[1].y).c_str());
        W tmp=file+L".native.tmp";
        Handle f(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
        DWORD n=0;
        if(!f||!WriteFile(f,buf,len,&n,nullptr)||n!=DWORD(len))return false;
        f.close();return MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    }
    void save(){saved=write();}
};