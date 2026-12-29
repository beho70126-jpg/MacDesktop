#pragma once
#include <atomic>
#include <thread>
// A short press of Win alone opens our menu. Raw input only tells about the keys: nothing is
// intercepted and nothing is stored. While Win is held, one unassigned key is pressed as well,
// so Windows takes the press for a shortcut and does not open Start at all.
struct WinTap {
    enum Result {None,Mask,Tap};
    static constexpr int blank=0xe8; // a key code that no keyboard has
    bool down=false,clean=false;
    double last=0;
    Result key(int code,bool up,bool modifiers,double t){
        if(code==blank||code>=0xff)return None;
        if(code!=VK_LWIN&&code!=VK_RWIN){if(!up)clean=false;return None;}
        if(up){
            bool tap=down&&clean;
            down=clean=false;return tap?Tap:None;
        }
        // Win+L never reports the release. A repeat comes at once, a new press much later.
        bool repeat=down&&t-last<1200;
        last=t;
        if(repeat)return None;
        down=true;clean=!modifiers;return clean?Mask:None;
    }
};
struct WinKey {
    atomic<bool> start=false;       // Start is open: the press must reach it and close it
    atomic<ULONGLONG> passUntil=0;  // our own press that is meant for Windows
    atomic<ULONGLONG> shortcut=0;   // when Win was last used together with another key
    // Asks the keyboard itself: a message about the second key may be missing, as with Win+D.
    static bool others(){
        bool any=false;
        for(int k=8;k<0xff;k++)if(k!=VK_LWIN&&k!=VK_RWIN&&k!=WinTap::blank&&(GetAsyncKeyState(k)&0x8001))any=true;
        return any;
    }
    HWND target=nullptr;
    UINT message=0;
    thread worker;
    atomic<DWORD> id=0;
    void run(HANDLE ready){
        // A thread of its own: the answer must come before the key is released, even during a redraw.
        HWND w=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
        RAWINPUTDEVICE keyboard{1,6,RIDEV_INPUTSINK,w};
        if(!w||!RegisterRawInputDevices(&keyboard,1,sizeof(keyboard)))logEvent("raw input unavailable",GetLastError());
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_HIGHEST);
        id=GetCurrentThreadId();SetEvent(ready);
        WinTap tap;MSG m;
        while(GetMessageW(&m,nullptr,0,0)>0){
            RAWINPUT raw{};UINT size=sizeof(raw);
            if(m.message==WM_INPUT&&GetRawInputData(HRAWINPUT(m.lParam),RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER))!=UINT(-1)&&
               raw.header.dwType==RIM_TYPEKEYBOARD){
                auto& k=raw.data.keyboard;
                auto held=[](int key){return (GetAsyncKeyState(key)&0x8000)!=0;};
                bool native=start||GetTickCount64()<passUntil;
                auto result=tap.key(k.VKey,k.Flags&RI_KEY_BREAK,native||held(VK_CONTROL)||held(VK_SHIFT)||held(VK_MENU),double(GetTickCount64()));
                bool win=k.VKey==VK_LWIN||k.VKey==VK_RWIN;
                if(!win&&k.VKey!=WinTap::blank&&k.VKey<0xff&&(held(VK_LWIN)||held(VK_RWIN)))shortcut=GetTickCount64();
                if(result==WinTap::Tap&&others()){shortcut=GetTickCount64();result=WinTap::None;}
                if(result==WinTap::Mask){
                    others(); // forget what was pressed before
                    INPUT in[2]{};
                    for(auto& i:in){i.type=INPUT_KEYBOARD;i.ki.wVk=WinTap::blank;}
                    in[1].ki.dwFlags=KEYEVENTF_KEYUP;SendInput(2,in,sizeof(INPUT));
                }else if(result==WinTap::Tap)PostMessageW(target,message,0,0);
            }
            DispatchMessageW(&m);
        }
        keyboard={1,6,RIDEV_REMOVE,nullptr};RegisterRawInputDevices(&keyboard,1,sizeof(keyboard));
        if(w)DestroyWindow(w);
    }
    void sync(bool on,HWND notify,UINT msg){
        if(on==worker.joinable())return;
        if(!on){PostThreadMessageW(id,WM_QUIT,0,0);worker.join();return;}
        target=notify;message=msg;
        HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!ready)return;
        // Without the thread Start opens first and is replaced afterwards, as before.
        try{worker=thread([this,ready]{run(ready);});WaitForSingleObject(ready,INFINITE);}catch(const system_error&){}
        CloseHandle(ready);
    }
};
static WinKey winKey;