#pragma once
#include "screens.h"
// Our own window of the same class (tray.h) carries this title. Explorer's has none.
inline constexpr auto trayMark=L"MacDesktop";
inline HWND explorerTray(){
    for(HWND w=nullptr;(w=FindWindowExW(nullptr,w,L"Shell_TrayWnd",nullptr));){
        wchar_t title[16]{};InternalGetWindowText(w,title,16); // asks no other thread, so it cannot hang
        if(wcscmp(title,trayMark))return w;
    }
    return nullptr;
}
// Explorer gives every further monitor a taskbar of another class.
inline constexpr auto otherTray=L"Shell_SecondaryTrayWnd";
inline HWND ownTray(){
    if(!screen::second)return explorerTray();
    for(HWND w=nullptr;(w=FindWindowExW(nullptr,w,otherTray,nullptr));)if(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST)==screen::monitor())return w;
    return nullptr;
}
// Temporary visibility only. Never change the user's saved taskbar settings.
inline bool showTray(HWND task,bool hide){
    if(!task)return false;
    static constexpr auto owner=L"MacDesktop.RestoreTray.02";
    if(hide){
        if(!IsWindowVisible(task))return GetPropW(task,owner)!=nullptr;
        if(!SetPropW(task,owner,HANDLE(1)))return false;
        if(!ShowWindowAsync(task,SW_HIDE)){RemovePropW(task,owner);return false;}
        return true;
    }
    if(GetPropW(task,owner)&&ShowWindowAsync(task,SW_SHOWNOACTIVATE)){
        // Queuing a request is not confirmation. Leave the marker for rescue
        // when Explorer is unresponsive instead of losing the only retry.
        for(int i=0;i<12&&!IsWindowVisible(task);i++)Sleep(10);
        if(IsWindowVisible(task))RemovePropW(task,owner);
    }
    return false;
}
// Gives back the taskbars that copies of the program have hidden.
inline void otherTrays(){for(HWND w=nullptr;(w=FindWindowExW(nullptr,w,otherTray,nullptr));)showTray(w,false);}
// Each process hides the taskbar of its own monitor. The guard and the main process give all of them back.
inline bool taskbar(bool hide){
    if(hide&&WaitForSingleObject(stopEvent,0)==WAIT_OBJECT_0)hide=false;
    if(!hide&&!screen::second)otherTrays();
    return showTray(ownTray(),hide);
}
