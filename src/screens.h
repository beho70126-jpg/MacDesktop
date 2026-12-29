#pragma once
#include "common.h"
#include <shellscalingapi.h>
#include <cmath>
// One process paints one monitor. The main one has the primary monitor and starts a copy of itself for each
// further one (copies.h). Inside a process every place counts from the corner of its own monitor:
// only calls to Windows need the place on the whole desktop.
namespace screen {
inline constexpr auto helper=L"MacDesktop.Screen"; // class of the dock window of a copy
struct Place {int x=0,y=0,w=0,h=0,dpi=96;bool operator==(const Place&)const=default;};
inline bool second=false; // this process is such a copy
inline Place here;        // its monitor. The corner of the primary one is always 0,0
inline HWND self=nullptr; // our dock window
inline int width(){return second?here.w:GetSystemMetrics(SM_CXSCREEN);}
inline int height(){return second?here.h:GetSystemMetrics(SM_CYSCREEN);}
inline int dpi(){return second?here.dpi:int(GetDpiForSystem());}
inline RECT bounds(){return {here.x,here.y,here.x+width(),here.y+height()};} // on the whole desktop
inline HMONITOR monitor(){RECT r=bounds();return MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST);}
inline bool many(){return second||GetSystemMetrics(SM_CMONITORS)>1;}
inline BOOL pointer(POINT* p){if(!GetCursorPos(p))return FALSE;p->x-=here.x;p->y-=here.y;return TRUE;}
inline RECT work(){
    RECT r{};MONITORINFO m{sizeof(m)};
    if(!second)SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);else if(GetMonitorInfoW(monitor(),&m))r=m.rcWork;
    return r;
}
// The monitor under a point, both counted from our corner. A window of ours may have been dragged to another one.
inline RECT around(POINT p){
    RECT r{0,0,width(),height()};MONITORINFO m{sizeof(m)};if(PtInRect(&r,p)||!many())return r;
    if(GetMonitorInfoW(MonitorFromPoint({p.x+here.x,p.y+here.y},MONITOR_DEFAULTTONEAREST),&m)){r=m.rcMonitor;OffsetRect(&r,-here.x,-here.y);}
    return r;
}
inline RECT around(HWND owner){
    RECT r{};if(!owner||!GetWindowRect(owner,&r))return around(POINT{});
    return around(POINT{(r.left+r.right)/2-here.x,(r.top+r.bottom)/2-here.y});
}
// Whether a window belongs to our monitor: its middle decides.
inline bool mine(HWND w){
    RECT r{},b=bounds();if(!GetWindowRect(w,&r))return true;
    const POINT c{(r.left+r.right)/2,(r.top+r.bottom)/2};
    return PtInRect(&b,c)||(!MonitorFromPoint(c,MONITOR_DEFAULTTONULL)&&MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST)==monitor());
}
// Puts a window that was called from another monitor there, where the pointer is.
inline void bring(HWND w){
    POINT p{};RECT r{};MONITORINFO m{sizeof(m)};if(!w||IsZoomed(w)||!GetCursorPos(&p))return;
    HMONITOR to=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);if(to==MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST)||!GetMonitorInfoW(to,&m)||!GetWindowRect(w,&r))return;
    auto& a=m.rcWork;const LONG cx=min(r.right-r.left,a.right-a.left),cy=min(r.bottom-r.top,a.bottom-a.top);
    SetWindowPos(w,nullptr,(a.left+a.right-cx)/2,(a.top+a.bottom-cy)/2,cx,cy,SWP_NOZORDER);
}
struct Unit {Place at;bool main=false;unsigned key=0;}; // key: this very monitor in this very socket
inline vector<Unit> sample; // for the previews
inline vector<Unit> units(){
    if(!sample.empty())return sample;
    vector<Unit> all;
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR m,HDC,LPRECT,LPARAM out)->BOOL{
        MONITORINFOEXW i{};i.cbSize=sizeof(i);UINT x=96,y=96;
        if(!GetMonitorInfoW(m,&i)||IsRectEmpty(&i.rcMonitor))return TRUE;
        GetDpiForMonitor(m,MDT_EFFECTIVE_DPI,&x,&y);DISPLAY_DEVICEW d{};d.cb=sizeof(d);
        const bool known=EnumDisplayDevicesW(i.szDevice,0,&d,EDD_GET_DEVICE_INTERFACE_NAME)&&*d.DeviceID;
        unsigned key=2166136261u;for(auto p=known?d.DeviceID:i.szDevice;*p;p++)key=(key^*p)*16777619u;
        auto& r=i.rcMonitor;
        reinterpret_cast<vector<Unit>*>(out)->push_back({{r.left,r.top,r.right-r.left,r.bottom-r.top,int(x)},(i.dwFlags&MONITORINFOF_PRIMARY)!=0,key});
        return TRUE;
    },LPARAM(&all));
    stable_sort(all.begin(),all.end(),[](auto& a,auto& b){return a.main>b.main;});
    return all;
}
inline unsigned key(){
    static Place at;static unsigned found=0;if(!second)return 0;if(found&&at==here)return found;
    at=here;found=1;for(auto& u:units())if(u.at==here)found=u.key;
    return found;
}
// What a further monitor may have of its own. A file per group keeps the values, even while the group is switched off.
enum Own {OwnWidgets,OwnWall,OwnBar,OwnKinds};
inline wstring ownFile(unsigned key,int kind=-1){
    wchar_t s[48];if(kind<0)swprintf(s,48,L"\\screen-%08x.ini",key);else swprintf(s,48,L"\\screen-%08x-%d.ini",key,kind);
    return ini.substr(0,ini.rfind(L'\\'))+s;
}
inline int own(unsigned key){
    int bits=int(GetPrivateProfileIntW(L"Screen",L"Own",0,ownFile(key).c_str()));
    for(int i=0;i<OwnKinds;i++)if(!exists(ownFile(key,i)))bits&=~(1<<i);
    return bits&((1<<OwnKinds)-1);
}
// Switched on for the first time it begins as a copy of what all monitors have.
inline bool setOwn(unsigned key,int kind,bool on){
    if(on&&!exists(ownFile(key,kind))&&!CopyFileW(ini.c_str(),ownFile(key,kind).c_str(),TRUE))return false;
    const int bits=on?own(key)|1<<kind:own(key)&~(1<<kind);
    return WritePrivateProfileStringW(L"Screen",L"Own",to_wstring(bits).c_str(),ownFile(key).c_str())!=0;
}
// How small this monitor is beside the primary one: 1 is the same or larger.
inline float relative(){
    if(!second)return 1;
    const double k=GetDpiForSystem()/96.,mine=double(here.w)*here.h/(here.dpi/96.*here.dpi/96.),big=GetSystemMetrics(SM_CXSCREEN)/k*GetSystemMetrics(SM_CYSCREEN)/k;
    return float(clamp(sqrt(mine/max(1.,big)),.6,1.));
}
// What the processes tell each other. The first ones are bits: a file was written, read it again.
inline constexpr UINT message=WM_APP+60;
enum Word {Settings=1,Order=2,Plans=4,Marks=8,Weather=16,Files=31,ClockOn=32,ClockOff,OpenMenu,OpenNotes,Restart};
inline void tell(int word){
    if(!self||!many())return; // the tests have no dock of their own
    for(auto name:{cls,helper})for(HWND w=nullptr;(w=FindWindowExW(nullptr,w,name,nullptr));)if(w!=self)PostMessageW(w,message,word,0);
}
}