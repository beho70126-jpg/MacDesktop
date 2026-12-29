#pragma once
#include <thread>
#include <mutex>
// MacDesktop's own picture between the real wallpaper and the desktop icons.
// The user's wallpaper setting is never changed: the layer dies with this process.
// It lives on its own thread because a child of Explorer's window shares its input queue.
namespace wallpaper {
struct State {
    HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HWND window=nullptr;
    DWORD thread=0;
    int w=0,h=0;
    atomic<bool> film=false;  // the video card paints the window, see card.h
    mutex lock;
    unique_ptr<Canvas> image; // made and freed on the UI thread, read here under the lock
    ~State(){if(ready)CloseHandle(ready);}
};
static shared_ptr<State> state;
static int kind=-1;           // what moves
static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
    if(msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){
        auto s=(State*)GetWindowLongPtrW(w,GWLP_USERDATA);
        PAINTSTRUCT p{};HDC dc=BeginPaint(w,&p);
        if(s){
            lock_guard guard(s->lock);
            if(s->image&&!s->film)BitBlt(dc,0,0,s->w,s->h,s->image->dc,0,0,SRCCOPY);
        }
        EndPaint(w,&p);return 0;
    }
    if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(w,msg,a,b);
}
// Before Windows 11 24H2 the wallpaper lies in a window behind the icons, which Explorer makes when asked.
static HWND olderDesk(HWND desk){
    DWORD_PTR done=0;SendMessageTimeoutW(desk,0x052C,0xD,1,SMTO_ABORTIFHUNG,1000,&done);
    HWND found=nullptr;
    EnumWindows([](HWND w,LPARAM out)->BOOL{
        if(FindWindowExW(w,nullptr,L"SHELLDLL_DefView",nullptr))*(HWND*)out=FindWindowExW(nullptr,w,L"WorkerW",nullptr);
        return !*(HWND*)out;
    },LPARAM(&found));
    return found;
}
static void run(shared_ptr<State> s){
    MSG msg;
    PeekMessageW(&msg,nullptr,0,0,PM_NOREMOVE); // create the queue before anyone posts WM_QUIT
    s->thread=GetCurrentThreadId();
    HWND desk=FindWindowW(L"Progman",nullptr);
    HWND icons=desk?FindWindowExW(desk,nullptr,L"SHELLDLL_DefView",nullptr):nullptr;
    const bool older=desk&&!(GetWindowLongPtrW(desk,GWL_EXSTYLE)&WS_EX_NOREDIRECTIONBITMAP);
    if(older)desk=olderDesk(desk);
    if(desk&&(older||icons)){
        WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpszClassName=L"MacDesktop.Wallpaper";RegisterClassW(&wc);
        POINT origin{screen::here.x,screen::here.y};ScreenToClient(desk,&origin);
        s->window=CreateWindowExW((older?0:WS_EX_LAYERED)|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_NOPARENTNOTIFY,
            wc.lpszClassName,L"",WS_CHILD,origin.x,origin.y,s->w,s->h,desk,nullptr,wc.hInstance,nullptr);
        if(s->window){
            SetWindowLongPtrW(s->window,GWLP_USERDATA,LONG_PTR(s.get()));
            SetWindowPos(s->window,older?HWND_TOP:icons,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            // UpdateLayeredWindow reports success under Progman but nothing appears. Ordinary painting does.
            if(!older)SetLayeredWindowAttributes(s->window,0,255,LWA_ALPHA);
        }
    }
    HWND window=s->window;
    SetEvent(s->ready);
    if(!window)return;
    while(GetMessageW(&msg,nullptr,0,0)>0)DispatchMessageW(&msg);
    if(IsWindow(window))DestroyWindow(window);
    if(older)RedrawWindow(desk,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE); // the usual wallpaper comes back
}
static void hide(){
    if(state){
        {lock_guard guard(state->lock);state->image.reset();}
        if(state->thread)PostThreadMessageW(state->thread,WM_QUIT,0,0);
    }
    state.reset();kind=-1;
}
// Snow, rain or a little dust in the light. Only the small places that change are drawn again.
struct Flake {float x,y,vx,vy,size,alpha;RECT last;vector<uint32_t> under;}; // under: the picture this one covers
static vector<Flake> flakes;
// Later ones may lie on earlier ones, so they are taken off in the opposite order.
static void lift(uint32_t* px,int w){
    for(size_t i=flakes.size();i--;){
        auto& f=flakes[i];const int n=f.last.right-f.last.left;
        for(LONG y=f.last.top;y<f.last.bottom;y++)memcpy(px+size_t(y)*w+f.last.left,&f.under[size_t(y-f.last.top)*n],size_t(n)*4);
    }
}
static bool drift(int mood){
    if(!state||!IsWindow(state->window))return false;
    lock_guard guard(state->lock);if(!state->image)return false;
    auto px=static_cast<uint32_t*>(state->image->pixels);const int w=state->w,h=state->h;static unsigned seed=9173;
    auto random=[&]{seed=seed*1664525+1013904223;return (seed>>8&0xffff)/65536.f;};
    if(mood!=kind){
        if(kind>=0){lift(px,w);InvalidateRect(state->window,nullptr,FALSE);}
        kind=mood;flakes.assign(mood==1?120:mood==2?90:40,{});
        for(auto& f:flakes){
            float deep=.4f+.6f*random();
            f={random()*w,random()*h,mood==2?1.5f*deep:(random()-.5f)*.9f,mood==1?1.2f*deep+.3f:mood==2?26*deep:-.25f*deep,mood==2?16*deep:mood==1?1+2.4f*deep:1+1.6f*deep,mood==1?.75f*deep:mood==2?.30f*deep:.34f*deep,{},{}};
        }
    }
    lift(px,w);
    for(auto& f:flakes){
        f.x+=f.vx+(mood==1?.5f*sinf(f.y*.013f+f.size*9):0);f.y+=f.vy;
        if(f.y>h+20)f.y=-10,f.x=random()*w;
        if(f.y<-20)f.y=h+10,f.x=random()*w;
        f.x=f.x<-10?w+8:f.x>w+10?-8:f.x;
        RECT all{0,0,w,h},now{int(f.x-f.size-1),int(f.y-f.size-1),int(f.x+f.size+2),int(f.y+f.size+2)};
        if(mood==2)now={int(f.x),int(f.y),int(f.x)+1,int(f.y+f.size)};
        RECT before=f.last;if(!IntersectRect(&f.last,&now,&all))f.last={};
        f.under.clear();for(LONG y=f.last.top;y<f.last.bottom;y++)f.under.insert(f.under.end(),px+size_t(y)*w+f.last.left,px+size_t(y)*w+f.last.right);
        for(LONG y=f.last.top;y<f.last.bottom;y++)for(LONG x=f.last.left;x<f.last.right;x++){
            float a=f.alpha;if(mood!=2)a*=clamp(f.size-hypotf(x+.5f-f.x,y+.5f-f.y)+.5f,0.f,1.f);
            auto& p=px[size_t(y)*w+x];uint32_t v=0;for(int s=0;s<24;s+=8){int c=p>>s&255;v|=uint32_t(c+(255-c)*a)<<s;}
            p=v|0xff000000;
        }
        RECT both{};UnionRect(&both,&before,&f.last);if(!IsRectEmpty(&both))InvalidateRect(state->window,&both,FALSE);
    }
    return true;
}
static bool show(int id,int w,int h,int minute){
    if(!state||!IsWindow(state->window)||state->w!=w||state->h!=h){
        hide();
        auto s=make_shared<State>();s->w=w;s->h=h;
        try{thread(run,s).detach();}catch(const system_error&){return false;}
        bool started=WaitForSingleObject(s->ready,2000)==WAIT_OBJECT_0;
        state=s;
        if(!started||!s->window){hide();return false;}
    }
    auto image=make_unique<Canvas>(w,h);
    image->begin();image->photo({0,0,float(w),float(h)},id,minute);
    if(!image->end())return false;
    GdiFlush();
    {lock_guard guard(state->lock);swap(state->image,image);kind=-1;}
    InvalidateRect(state->window,nullptr,FALSE);
    ShowWindowAsync(state->window,SW_SHOWNOACTIVATE);
    return true;
}
}