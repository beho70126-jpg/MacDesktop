#pragma once
#include "shell.h"
// The processes of the further monitors, kept by the main one.
// Each costs memory of its own, but a fault on one monitor cannot stop the others.
struct Copies {
    struct One {screen::Place at;HANDLE process=nullptr;double hung=0,leave=0;vector<ULONGLONG> falls;};
    vector<One> list;
    static vector<screen::Place> monitors(){
        vector<screen::Place> all;for(auto& u:screen::units())if(!u.main)all.push_back(u.at);
        return all;
    }
    static HWND dockOf(const One& o){
        if(!o.process)return nullptr;
        for(HWND w=nullptr;(w=FindWindowExW(nullptr,w,screen::helper,nullptr));){DWORD pid=0;GetWindowThreadProcessId(w,&pid);if(pid==GetProcessId(o.process))return w;}
        return nullptr;
    }
    static void start(One& o){
        auto& p=o.at;wstring args=L"/ui "+to_wstring(GetCurrentProcessId());
        for(int n:{p.x,p.y,p.w,p.h,p.dpi})args+=L" "+to_wstring(n);
        o.process=launch(installed()?app:exe,args);o.hung=0;
        if(!o.process)logEvent("screen launch",GetLastError());
    }
    // Follows the monitors that are plugged in now.
    void sync(bool wanted){
        auto now=wanted?monitors():vector<screen::Place>{};const double t=motion::now();
        for(auto& o:list)if(!o.leave&&find(now.begin(),now.end(),o.at)==now.end()){o.leave=t;if(HWND w=dockOf(o))PostMessageW(w,WM_CLOSE,0,0);}
        for(auto& p:now)if(none_of(list.begin(),list.end(),[&](auto& o){return !o.leave&&o.at==p;})){list.push_back({p});start(list.back());}
    }
    void watch(){
        const double t=motion::now();
        for(size_t i=list.size();i--;){
            auto& o=list[i];const bool ended=!o.process||WaitForSingleObject(o.process,0)==WAIT_OBJECT_0;
            if(!ended){
                HWND w=dockOf(o);if(!w||!IsHungAppWindow(w))o.hung=0;else if(!o.hung)o.hung=t;
                if((o.leave&&t-o.leave>3000)||(o.hung&&t-o.hung>5000))TerminateProcess(o.process,2);
                continue;
            }
            if(o.process){CloseHandle(o.process);o.process=nullptr;otherTrays();o.falls.push_back(GetTickCount64());if(!o.leave)logEvent("screen exit");}
            if(o.leave){list.erase(list.begin()+i);continue;}
            // Three faults in five minutes: that monitor stays with the usual Windows until the next start.
            erase_if(o.falls,[](auto at){return GetTickCount64()-at>300000&&at;});
            if(o.falls.size()<3)start(o);else o.falls.assign(3,0);
        }
    }
    // The copy on the monitor under the pointer.
    HWND under()const{
        POINT p{};if(list.empty()||!GetCursorPos(&p))return nullptr;
        for(auto& o:list){RECT r{o.at.x,o.at.y,o.at.x+o.at.w,o.at.y+o.at.h};if(!o.leave&&PtInRect(&r,p))return dockOf(o);}
        return nullptr;
    }
    // Before our own end: they must give the taskbars back.
    void end(){
        for(auto& o:list)if(HWND w=dockOf(o))PostMessageW(w,WM_CLOSE,0,0);
        const auto until=GetTickCount64()+450;
        for(auto& o:list)if(o.process){
            const auto now=GetTickCount64();if(WaitForSingleObject(o.process,now<until?DWORD(until-now):0)==WAIT_TIMEOUT)TerminateProcess(o.process,2);
            CloseHandle(o.process);
        }
        if(!list.empty())otherTrays();
        list.clear();
    }
};
static Copies copies;