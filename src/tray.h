#pragma once
#include "thumbs.h"
#include "shell.h"
// The icons that programs put next to the Windows clock. Programs send them to the window of the
// taskbar, found by its class. A window of ours with the same class stands before it, reads what
// passes and hands everything on to Explorer, so the real tray always stays complete.
// Nothing is injected and no memory of other programs is read. When we are gone, so is the window.
namespace traybox {
struct Item {
    HWND w=nullptr;UINT id=0,message=0,version=0;
    GUID guid{};bool named=false,hidden=false;
    wstring tip;shared_ptr<Picture> pic;
};
// What Shell_NotifyIcon sends, the same in 32 and 64 bit programs.
#pragma pack(push,4)
struct Packet {
    DWORD signature,what,size,window,id,flags,message,icon;
    wchar_t tip[128];
    DWORD state,mask;
    wchar_t info[256];
    DWORD version;
    wchar_t title[64];
    DWORD infoFlags;GUID guid;DWORD balloon;
};
#pragma pack(pop)
static_assert(sizeof(Packet)==964);
static mutex guard;
static vector<Item> items;
static HWND window=nullptr,notify=nullptr;
static UINT notice=0;
static thread worker;
static atomic<DWORD> workerId=0;
static atomic<ULONGLONG> called=0; // when we asked the programs to show their icons again

static shared_ptr<Picture> picture(HICON icon){
    ICONINFO info{};if(!icon||!GetIconInfo(icon,&info))return nullptr;
    BITMAP size{};GetObjectW(info.hbmColor?info.hbmColor:info.hbmMask,sizeof(size),&size);
    if(info.hbmColor)DeleteObject(info.hbmColor);
    if(info.hbmMask)DeleteObject(info.hbmMask);
    const int n=clamp(int(size.bmWidth),16,64);
    auto out=make_shared<Picture>();void* bits=nullptr;
    BITMAPINFO bm{};bm.bmiHeader={sizeof(BITMAPINFOHEADER),n,-n,1,32,BI_RGB};
    HDC dc=CreateCompatibleDC(nullptr);HBITMAP bmp=CreateDIBSection(dc,&bm,DIB_RGB_COLORS,&bits,nullptr,0);
    if(bmp){
        auto old=SelectObject(dc,bmp);auto px=static_cast<BYTE*>(bits);const size_t bytes=size_t(n)*n*4;
        if(DrawIconEx(dc,0,0,icon,n,n,0,nullptr,DI_NORMAL)){
            GdiFlush();out->px.assign(px,px+bytes);out->w=out->h=n;
            bool clear=true;for(size_t i=3;i<bytes&&clear;i+=4)clear=!px[i];
            if(clear){ // an old icon without transparency of its own: the mask tells its shape
                memset(px,0,bytes);DrawIconEx(dc,0,0,icon,n,n,0,nullptr,DI_MASK);GdiFlush();
                for(size_t i=0;i<bytes;i+=4){
                    out->px[i+3]=px[i]?0:255;if(px[i])out->px[i]=out->px[i+1]=out->px[i+2]=0;
                }
            }
            for(size_t i=0;i<bytes;i++)out->px[i]=min(out->px[i],out->px[i|3]);
        }
        SelectObject(dc,old);DeleteObject(bmp);
    }
    DeleteDC(dc);return out->w?out:nullptr;
}
static bool apply(const Packet& p){
    const HWND w=HWND(LONG_PTR(LONG(p.window)));const bool named=p.flags&NIF_GUID;
    DWORD pid=0;GetWindowThreadProcessId(w,&pid);
    shared_ptr<Picture> pic;
#ifndef LOCAL_TEST
    if(pid==GetCurrentProcessId())return false; // our own icon needs no place in our own bar
#endif
    if(p.what<=NIM_MODIFY&&(p.flags&NIF_ICON))pic=picture(HICON(LONG_PTR(LONG(p.icon))));
    lock_guard lock(guard);
    auto it=find_if(items.begin(),items.end(),[&](auto& i){return named?i.named&&IsEqualGUID(i.guid,p.guid):!i.named&&i.w==w&&i.id==p.id;});
    if(p.what==NIM_DELETE){if(it==items.end())return false;items.erase(it);return true;}
    if(p.what==NIM_SETVERSION){if(it!=items.end())it->version=p.version;return false;}
    if(p.what>NIM_MODIFY)return false;
    if(it==items.end()){
        if(!pid||items.size()>=200)return false;
        items.push_back({w,p.id});it=items.end()-1;it->named=named;it->guid=p.guid;
    }
    it->w=w;it->id=p.id;
    if(p.flags&NIF_MESSAGE)it->message=p.message;
    if(p.flags&NIF_TIP)it->tip.assign(p.tip,wcsnlen(p.tip,128));
    if(pic)it->pic=pic;
    if((p.flags&NIF_STATE)&&(p.mask&NIS_HIDDEN))it->hidden=p.state&NIS_HIDDEN;
    return true;
}
static vector<Item> shown(){
    lock_guard lock(guard);vector<Item> out;
    erase_if(items,[](auto& i){return !IsWindow(i.w);}); // the program was closed without saying goodbye
    for(auto& i:items)if(!i.hidden&&i.pic&&i.message)out.push_back(i);
    return out;
}
// The same messages Explorer sends for a click.
static void click(const Item& i,bool right,bool twice,POINT p){
    DWORD pid=0;GetWindowThreadProcessId(i.w,&pid);AllowSetForegroundWindow(pid);
    auto tell=[&](UINT event){
        if(i.version>=4)SendNotifyMessageW(i.w,i.message,MAKEWPARAM(p.x,p.y),MAKELPARAM(event,i.id));
        else SendNotifyMessageW(i.w,i.message,i.id,event);
    };
    tell(WM_MOUSEMOVE);
    if(right){tell(WM_RBUTTONDOWN);tell(WM_RBUTTONUP);if(i.version>=3)tell(WM_CONTEXTMENU);}
    else{tell(twice?WM_LBUTTONDBLCLK:WM_LBUTTONDOWN);tell(WM_LBUTTONUP);if(i.version>=3&&!twice)tell(NIN_SELECT);}
}
static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
    const bool data=msg==WM_COPYDATA;
    if(data||msg==WM_COMMAND||(msg>=WM_USER&&msg<0xc000)){
        // Some programs talk to the taskbar directly. Explorer answers them, not we.
        DWORD_PTR answer=0;HWND real=explorerTray();
        bool passed=real&&SendMessageTimeoutW(real,msg,a,b,SMTO_ABORTIFHUNG,3000,&answer);
        auto packet=reinterpret_cast<COPYDATASTRUCT*>(b);
        if(!data||!packet||packet->dwData!=1||!packet->lpData||packet->cbData<offsetof(Packet,tip))return answer;
        Packet p{};memcpy(&p,packet->lpData,min<size_t>(sizeof(p),packet->cbData));
        if(p.signature!=0x34753423)return answer;
        if(apply(p)&&notify)PostMessageW(notify,notice,0,0);
        // Explorer refuses an icon it already has. For the program that asks, it is there.
        return answer||!passed||p.what==NIM_ADD;
    }
    if(msg==WM_TIMER){
        // The taskbar moves to the front of all windows from time to time.
        if(FindWindowW(L"Shell_TrayWnd",nullptr)!=w){
            RECT r{};if(HWND real=explorerTray())GetWindowRect(real,&r);
            SetWindowPos(w,HWND_TOPMOST,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE);
        }
        return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
static void run(HANDLE ready,HDESK desk){
    SetThreadDesktop(desk); // the desktop of the thread that asked
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"Shell_TrayWnd";
    RegisterClassW(&wc);RECT r{};if(HWND real=explorerTray())GetWindowRect(real,&r);
    HWND w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,trayMark,WS_POPUP,
        r.left,r.top,r.right-r.left,r.bottom-r.top,nullptr,nullptr,wc.hInstance,nullptr);
    window=w;workerId=GetCurrentThreadId();SetEvent(ready);
    if(!w){logEvent("tray unavailable",GetLastError());return;}
    ChangeWindowMessageFilterEx(w,WM_COPYDATA,MSGFLT_ALLOW,nullptr);
    SetWindowPos(w,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    SetTimer(w,1,500,nullptr);
    MSG m;while(GetMessageW(&m,nullptr,0,0)>0)DispatchMessageW(&m);
    DestroyWindow(w);window=nullptr;UnregisterClassW(wc.lpszClassName,wc.hInstance);
}
static void sync(bool on,HWND target,UINT message){
    if(on==worker.joinable())return;
    if(!on){PostThreadMessageW(workerId,WM_QUIT,0,0);worker.join();lock_guard lock(guard);items.clear();return;}
    notify=target;notice=message;
    HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!ready)return;
    try{worker=thread(run,ready,GetThreadDesktop(GetCurrentThreadId()));WaitForSingleObject(ready,INFINITE);}catch(const system_error&){}
    CloseHandle(ready);
#ifndef LOCAL_TEST
    // Programs that are already running add their icons once more, as after a restart of Explorer.
    if(window){called=GetTickCount64();SendNotifyMessageW(HWND_BROADCAST,RegisterWindowMessageW(L"TaskbarCreated"),0,0);}
#endif
}
}
