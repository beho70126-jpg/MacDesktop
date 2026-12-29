#pragma once
// Small live pictures of a program's windows above its dock icon. Windows draws them itself.
struct Peek {
    static constexpr float cellW=216,cellH=168,pad=10,head=30;
    static constexpr int most=5;
    HWND w=nullptr;
    int item=-1,hot=-1; // hot: the window, +100 for its close button
    float k=1;
    vector<HWND> list;
    vector<HTHUMBNAIL> pictures;
    vector<wstring> titles;
    unique_ptr<Canvas> image;
    function<void(HWND)> open; // chosen by a click
    static Box cell(int i){return {pad+i*cellW,pad,cellW-8,cellH};}
    int hit(float x,float y)const{
        for(int i=0;i<int(list.size());i++){
            Box b=cell(i);
            if(b.has(x,y))return x>b.x+b.w-30&&y<b.y+head?100+i:i;
        }
        return -1;
    }
    void paint(){
        if(!image)return;
        auto& c=*image;c.begin();
        {
            Transform tr(c,at(0,0,k));
            c.box({0,0,float(image->width)/k,float(image->height)/k},0,prefs.dark?0x262730:0xf1f3f9);
            for(int i=0;i<int(list.size());i++){
                Box b=cell(i);
                if(hot%100==i&&hot>=0)c.box(b,10,prefs.dark?white:ink,.10f);
                c.text(titles[i],{b.x+10,b.y,b.w-44,head},12.5f,prefs.dark?white:ink,550);
                if(hot%100==i&&hot>=0){
                    if(hot>=100)c.box({b.x+b.w-28,b.y+4,24,22},6,0xe5484d);
                    c.sym(0xe8bb,{b.x+b.w-28,b.y+4,24,22},9,hot>=100?white:prefs.dark?white:ink);
                }
                c.box({b.x+8,b.y+head+2,b.w-16,b.h-head-10},6,prefs.dark?0x1a1b22:0xdfe3ec);
            }
        }
        c.end();InvalidateRect(w,nullptr,FALSE);
    }
    void hide(){
        for(auto h:pictures)DwmUnregisterThumbnail(h);
        pictures.clear();list.clear();titles.clear();item=hot=-1;image.reset();
        if(w)ShowWindow(w,SW_HIDE);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM a,LPARAM b);
    // The point is the middle of the edge that touches the dock. side as in the settings.
    bool show(int id,const vector<HWND>& windows,POINT at,int side,float scale,int sw,int sh){
        if(!w){
            WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
            wc.lpszClassName=L"MacDesktop.Peek";wc.hCursor=LoadCursorW(nullptr,IDC_HAND);RegisterClassW(&wc);
            w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,wc.lpszClassName,L"MacDesktop Peek",WS_POPUP,
                0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
            int round=2;if(w)DwmSetWindowAttribute(w,33,&round,sizeof(round)); // rounded corners of Windows 11
        }
        if(!w)return false;
        hide();
        for(auto h:windows)if(IsWindow(h)&&int(list.size())<most){
            wchar_t title[160]{};GetWindowTextW(h,title,160);
            list.push_back(h);titles.push_back(title);
        }
        if(list.empty())return false;
        item=id;k=min(scale,(sw-16)/(list.size()*cellW+2*pad));
        int width=lround((list.size()*cellW+2*pad-8)*k),height=lround((cellH+2*pad)*k);
        int x=side==1?at.x-width:side==2?at.x:at.x-width/2,y=side?at.y-height/2:at.y-height;
        x=clamp(x,6,max(6,sw-width-6));y=clamp(y,6,max(6,sh-height-6));
        image=make_unique<Canvas>(width,height);
        SetWindowPos(w,HWND_TOPMOST,x+screen::here.x,y+screen::here.y,width,height,SWP_NOACTIVATE);
        for(int i=0;i<int(list.size());i++){
            HTHUMBNAIL h=nullptr;SIZE size{};
            if(FAILED(DwmRegisterThumbnail(w,list[i],&h)))continue;
            pictures.push_back(h);
            Box b=cell(i),room{b.x+10,b.y+head+4,b.w-20,b.h-head-14};
            if(FAILED(DwmQueryThumbnailSourceSize(h,&size))||size.cx<1||size.cy<1)continue;
            float f=min({room.w/size.cx,room.h/size.cy,1.f}),pw=size.cx*f,ph=size.cy*f;
            float px=room.x+(room.w-pw)/2,py=room.y+(room.h-ph)/2;
            DWM_THUMBNAIL_PROPERTIES p{};p.dwFlags=DWM_TNP_RECTDESTINATION|DWM_TNP_VISIBLE|DWM_TNP_OPACITY;
            p.rcDestination={lround(px*k),lround(py*k),lround((px+pw)*k),lround((py+ph)*k)};p.fVisible=TRUE;p.opacity=255;
            DwmUpdateThumbnailProperties(h,&p);
        }
        paint();ShowWindow(w,SW_SHOWNOACTIVATE);return true;
    }
    bool has(POINT p)const{RECT r{};p.x+=screen::here.x;p.y+=screen::here.y;return item>=0&&GetWindowRect(w,&r)&&PtInRect(&r,p);}
};
static Peek peek;
LRESULT CALLBACK Peek::proc(HWND hwnd,UINT msg,WPARAM a,LPARAM b){
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(msg==WM_PAINT){
        PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);
        if(peek.image)BitBlt(dc,0,0,peek.image->width,peek.image->height,peek.image->dc,0,0,SRCCOPY);
        EndPaint(hwnd,&ps);return 0;
    }
    if(peek.item<0)return DefWindowProcW(hwnd,msg,a,b);
    int id=msg==WM_MOUSELEAVE?-1:peek.hit(GET_X_LPARAM(b)/peek.k,GET_Y_LPARAM(b)/peek.k);
    if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
        if(msg==WM_MOUSEMOVE){TRACKMOUSEEVENT e{sizeof(e),TME_LEAVE,hwnd,0};TrackMouseEvent(&e);}
        if(id!=peek.hot){peek.hot=id;peek.paint();}
        return 0;
    }
    if(msg==WM_LBUTTONUP&&id>=0){
        HWND chosen=peek.list[id%100];
        if(id>=100)PostMessageW(chosen,WM_CLOSE,0,0);
        peek.hide();
        if(id<100&&peek.open)peek.open(chosen);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,a,b);
}
