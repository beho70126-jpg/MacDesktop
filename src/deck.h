#pragma once
#include <set>
#include "peek.h"
#include <shldisp.h>
// Placing, switching and remembering the windows of other programs. Only ordinary window
// functions are used: nothing gets into another process and there are no global hooks.
enum Zone {NoZone,LeftHalf,RightHalf,TopHalf,BottomHalf,TopLeft,TopRight,BottomLeft,BottomRight,Whole,Middle,ZoneCount};
static const wchar_t* zoneNames[]={L"",ru(L"Левая половина"),ru(L"Правая половина"),ru(L"Верхняя половина"),ru(L"Нижняя половина"),
    ru(L"Сверху слева"),ru(L"Сверху справа"),ru(L"Снизу слева"),ru(L"Снизу справа"),ru(L"Весь экран"),ru(L"По центру")};
static RECT zoneRect(Zone z,RECT a){
    const LONG w=a.right-a.left,h=a.bottom-a.top,x=a.left+w/2,y=a.top+h/2;
    if(z==LeftHalf||z==TopLeft||z==BottomLeft)a.right=x;
    if(z==RightHalf||z==TopRight||z==BottomRight)a.left=x;
    if(z==TopHalf||z==TopLeft||z==TopRight)a.bottom=y;
    if(z==BottomHalf||z==BottomLeft||z==BottomRight)a.top=y;
    if(z==Middle)a={x-w/3,y-h*2/5,x+w/3,y+h*2/5};
    return a;
}
// What an arrow does with a window that is already in a zone. NoZone returns it to its old place.
static Zone nextZone(Zone now,int key){
    const bool top=now==TopHalf||now==TopLeft||now==TopRight,low=now==BottomHalf||now==BottomLeft||now==BottomRight;
    switch(key){
    case VK_LEFT:return top?TopLeft:low?BottomLeft:LeftHalf;
    case VK_RIGHT:return top?TopRight:low?BottomRight:RightHalf;
    case VK_UP:return now==LeftHalf||now==TopLeft?TopLeft:now==RightHalf||now==TopRight?TopRight:
        now==BottomLeft?LeftHalf:now==BottomRight?RightHalf:now==Whole||now==TopHalf?TopHalf:Whole;
    case VK_DOWN:return now==LeftHalf?BottomLeft:now==RightHalf?BottomRight:now==TopLeft?LeftHalf:now==TopRight?RightHalf:
        now==TopHalf?Whole:now==Whole||low?NoZone:BottomHalf; // the lowest place leads back to the old size
    }
    return now;
}
static wstring exeOf(HWND w){
    DWORD pid=0,len=1024;wchar_t buf[1024]{};GetWindowThreadProcessId(w,&pid);
    if(auto p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid)){
        if(!QueryFullProcessImageNameW(p,0,buf,&len))*buf=0;
        CloseHandle(p);
    }
    return buf;
}
// The windows a person would count: with a title, not helpers, the front one first.
static vector<HWND> openWindows(){
    vector<HWND> out;
    EnumWindows([](HWND w,LPARAM arg)->BOOL{
        auto ex=GetWindowLongPtrW(w,GWL_EXSTYLE);
        if(!IsWindowVisible(w)||(ex&WS_EX_TOOLWINDOW)||(GetWindow(w,GW_OWNER)&&!(ex&WS_EX_APPWINDOW))||!GetWindowTextLengthW(w))return TRUE;
        DWORD cloaked=0;DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof(cloaked));
        wchar_t type[32]{};GetClassNameW(w,type,32);
        if(!cloaked&&wcscmp(type,L"Progman")&&wcscmp(type,L"WorkerW"))reinterpret_cast<vector<HWND>*>(arg)->push_back(w);
        return TRUE;
    },LPARAM(&out));
    return out;
}
struct Places {
    struct Old {RECT before,set;Zone zone;};
    map<HWND,Old> spots;
    set<HWND> lifted; // kept above the others by us
    static wstring path(){return root+L"\\places.txt";}
    Zone zoneOf(HWND w){
        RECT r{};GetWindowRect(w,&r);
        if(IsZoomed(w))return Whole;
        auto it=spots.find(w);return it!=spots.end()&&EqualRect(&it->second.set,&r)?it->second.zone:NoZone;
    }
    // Windows without a frame that can be dragged, such as games, are left alone.
    static bool movable(HWND w){return IsWindow(w)&&(GetWindowLongPtrW(w,GWL_STYLE)&WS_THICKFRAME)&&!IsHungAppWindow(w);}
    bool put(HWND w,Zone z){
        if(!movable(w))return false;
        erase_if(spots,[](auto& m){return !IsWindow(m.first);});
        RECT r{},frame{};GetWindowRect(w,&r);
        if(z==Whole)return ShowWindowAsync(w,SW_MAXIMIZE);
        const bool big=IsZoomed(w)||IsIconic(w);
        if(zoneOf(w)==NoZone||!spots.count(w)){
            WINDOWPLACEMENT p{sizeof(p)};
            if(big&&GetWindowPlacement(w,&p))spots[w].before=p.rcNormalPosition;else spots[w].before=r;
        }
        auto& m=spots[w];
        if(z==NoZone)m.set=m.before;
        else{
            MONITORINFO info{sizeof(info)};if(!GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&info))return false;
            m.set=zoneRect(z,info.rcWork);
            // Windows 11 draws the frame a little inside the window. Make the visible edges meet.
            if(SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&frame,sizeof(frame)))&&!IsIconic(w)){
                m.set.left-=clamp<LONG>(frame.left-r.left,0,16);m.set.top-=clamp<LONG>(big?0:frame.top-r.top,0,16);
                m.set.right+=clamp<LONG>(r.right-frame.right,0,16);m.set.bottom+=clamp<LONG>(r.bottom-frame.bottom,0,16);
            }
        }
        m.zone=z;
        if(big)ShowWindowAsync(w,SW_RESTORE);
        return SetWindowPos(w,nullptr,m.set.left,m.set.top,m.set.right-m.set.left,m.set.bottom-m.set.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_ASYNCWINDOWPOS);
    }
    static bool onTop(HWND w){return GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TOPMOST;}
    bool lift(HWND w,bool on){
        if(!SetWindowPos(w,on?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_ASYNCWINDOWPOS))return false;
        if(on)lifted.insert(w);else lifted.erase(w);
        return true;
    }
    void release(){for(auto w:exchange(lifted,{}))if(IsWindow(w))lift(w,false);}
    // One line for a window: program, class, state and place.
    static int keep(const vector<HWND>& list){
        auto f=_wfopen(path().c_str(),L"wt, ccs=UTF-8");if(!f)return -1;
        int n=0;
        for(auto w:list){
            WINDOWPLACEMENT p{sizeof(p)};wchar_t type[128]{};GetClassNameW(w,type,128);auto from=exeOf(w);
            if(!movable(w)||from.empty()||!GetWindowPlacement(w,&p))continue;
            auto& r=p.rcNormalPosition;n++;
            fwprintf(f,L"%d\t%ld\t%ld\t%ld\t%ld\t%ls\t%ls\n",IsIconic(w)?2:IsZoomed(w)?1:0,r.left,r.top,r.right,r.bottom,type,from.c_str());
        }
        return fclose(f)?-1:n;
    }
    static int back(const vector<HWND>& list){
        struct Line {int state;RECT r;wstring type,from;bool used=false;};
        vector<Line> lines;auto f=_wfopen(path().c_str(),L"rt, ccs=UTF-8");if(!f)return -1;
        wchar_t buf[1400];
        while(fgetws(buf,1400,f)&&lines.size()<200){
            Line l;wchar_t type[128]{};int at=0;buf[wcscspn(buf,L"\r\n")]=0;
            if(swscanf(buf,L"%d\t%ld\t%ld\t%ld\t%ld\t%127l[^\t]\t%n",&l.state,&l.r.left,&l.r.top,&l.r.right,&l.r.bottom,type,&at)<6||!at)continue;
            l.type=type;l.from=buf+at;
            if(l.r.right-l.r.left>40&&l.r.bottom-l.r.top>40&&MonitorFromRect(&l.r,MONITOR_DEFAULTTONULL))lines.push_back(l); // the monitor may be gone
        }
        fclose(f);
        int n=0;
        for(auto w:list){
            if(!movable(w))continue;
            wchar_t type[128]{};GetClassNameW(w,type,128);auto from=exeOf(w);
            for(auto& l:lines)if(!l.used&&l.type==type&&sameName(l.from,from)){
                WINDOWPLACEMENT p{sizeof(p)};GetWindowPlacement(w,&p);
                p.flags=WPF_ASYNCWINDOWPLACEMENT;p.rcNormalPosition=l.r;p.showCmd=l.state==2?SW_SHOWMINNOACTIVE:l.state?SW_SHOWMAXIMIZED:SW_SHOWNOACTIVATE;
                l.used=true;n+=SetWindowPlacement(w,&p)!=0;break;
            }
        }
        return n;
    }
};
static Places places;

// A dark sheet right under the window in use.
struct Shade {
    HWND w=nullptr;
    motion::Tween depth;
    bool on=false;
    void follow(HWND active,int sw,int sh,bool animate){
        if(!active&&!on)return;
        double t=motion::now();
        if(!w){
            WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"MacDesktop.Shade";
            wc.hbrBackground=HBRUSH(GetStockObject(BLACK_BRUSH));RegisterClassW(&wc);
            w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE,wc.lpszClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
            if(!w)return;
        }
        if(on!=bool(active)){on=active;depth.aim(t,on?125:0,animate?220:0);motion::frames.request();}
        if(active){
            // A dialog keeps the window it belongs to in the light.
            HWND under=GetAncestor(active,GA_ROOTOWNER);if(!under||!IsWindowVisible(under))under=active;
            RECT r{};GetWindowRect(w,&r);
            if(GetWindow(under,GW_HWNDNEXT)!=w||r.right!=screen::here.x+sw||r.bottom!=screen::here.y+sh)SetWindowPos(w,under,screen::here.x,screen::here.y,sw,sh,SWP_NOACTIVATE);
        }
        frame(t);
    }
    void frame(double t){
        if(!w)return;
        int v=lround(depth.value(t));
        if(!v&&!on){ShowWindow(w,SW_HIDE);return;}
        SetLayeredWindowAttributes(w,0,BYTE(clamp(v,1,255)),LWA_ALPHA);
        if(!IsWindowVisible(w))ShowWindow(w,SW_SHOWNOACTIVATE);
        if(depth.active(t))motion::frames.request();
    }
};
static Shade shade;

// Pictures of all the windows: over the whole screen, or as a small panel while Alt is held.
struct Deck {
    struct Tile {HWND w;wstring title,from;Box box;RECT real;bool folded;};
    HWND w=nullptr;
    bool strip=false,open=false;
    int hot=-1,chosen=0; // hot: +1000 for the close button
    float k=1;
    vector<Tile> tiles;
    vector<pair<HTHUMBNAIL,int>> pictures;
    unique_ptr<Canvas> image;
    motion::Tween fly;
    function<void(HWND)> choose;
    // Equal heights in as many rows as give the largest pictures.
    static vector<Box> spread(const vector<float>& aspects,Box room,float gap,float foot,float most){
        const int n=int(aspects.size());vector<Box> out(n);float best=0;
        for(int rows=1;rows<=n;rows++){
            auto from=[&](int r){return r*n/rows;};
            float h=min(most,(room.h-gap*(rows-1))/rows-foot);
            for(int r=0;r<rows;r++){
                float sum=0;for(int i=from(r);i<from(r+1);i++)sum+=aspects[i];
                h=min(h,(room.w-gap*(from(r+1)-from(r)-1))/sum);
            }
            if(h<=best)continue;
            best=h;float y=room.y+(room.h-rows*(h+foot)-gap*(rows-1))/2;
            for(int r=0;r<rows;r++,y+=h+foot+gap){
                float len=gap*(from(r+1)-from(r)-1);for(int i=from(r);i<from(r+1);i++)len+=aspects[i]*h;
                float x=room.x+(room.w-len)/2;
                for(int i=from(r);i<from(r+1);i++){out[i]={x,y,aspects[i]*h,h};x+=out[i].w+gap;}
            }
        }
        return out;
    }
    int hit(float x,float y)const{
        for(int i=0;i<int(tiles.size());i++){
            auto b=tiles[i].box;
            if(!strip&&Box{b.x+b.w-26,b.y+b.h+5,24,24}.has(x,y))return 1000+i;
            if(Box{b.x-8,b.y-8,b.w+16,b.h+44}.has(x,y))return i;
        }
        return -1;
    }
    void hide(){
        for(auto& p:pictures)DwmUnregisterThumbnail(p.first);
        pictures.clear();tiles.clear();open=false;hot=-1;fly.snap(1);image.reset();
        if(w)ShowWindow(w,SW_HIDE);
    }
    void paint(){
        if(!image)return;
        auto& c=*image;c.begin();
        {
            Transform tr(c,at(0,0,k));
            const float width=image->width/k,height=image->height/k;const bool dark=strip?prefs.dark:true;const Color fg=dark?white:ink;
            if(strip)c.box({0,0,width,height},0,dark?0x23242d:0xf1f3f9);
            else{c.photo({0,0,width,height},landscapes[wallNow()]);c.box({0,0,width,height},0,0x0b0d16,.62f);}
            for(int i=0;i<int(tiles.size());i++){
                auto& t=tiles[i];auto b=t.box;const bool lit=i==chosen;
                if(lit)c.box({b.x-9,b.y-9,b.w+18,b.h+46},13,accentColor(),strip?.9f:.75f);
                c.box(b,7,dark?0x2c2e3a:0xdfe3ec);
                auto icon=t.from.empty()?nullptr:launcher.icons.get(t.from,96);const bool drawn=icon&&icon->w;
                if(t.folded){
                    float side=min(64.f,b.h*.45f);Box pic{b.x+(b.w-side)/2,b.y+b.h/2-side*.7f,side,side};
                    if(drawn)drawPicture(c,*icon,pic,false);else c.sym(0xe737,pic,side*.6f,fg,.8f);
                    c.text(ru(L"Свёрнуто"),{b.x,b.y+b.h/2+side*.35f,b.w,22},12,fg,500,1,.7f);
                }
                float left=b.x+4;
                if(drawn){drawPicture(c,*icon,{left,b.y+b.h+7,22,22},false);left+=28;}
                c.text(t.title,{left,b.y+b.h+4,b.x+b.w-left-2,28},13,lit?white:fg,550);
            }
            // The button lies outside the picture: Windows draws the pictures above everything of ours.
            if(!strip&&hot>=0&&hot%1000<int(tiles.size())){
                auto b=tiles[hot%1000].box;Box x{b.x+b.w-26,b.y+b.h+5,24,24};
                c.box(x,7,0xe5484d,hot>=1000?1:.85f);c.sym(0xe8bb,x,9,white);
            }
            if(!strip)c.text(tiles.empty()?ru(L"Открытых окон нет"):ru(L"Щёлкните по окну, чтобы перейти в него"),{0,18,width,34},15,white,550,1,.85f);
        }
        c.end();InvalidateRect(w,nullptr,FALSE);
    }
    void frame(double t,bool force=false){
        if(!open||(!force&&!moving))return;
        float f=fly.value(t);moving=fly.active(t);
        for(auto& [h,i]:pictures){
            auto b=tiles[i].box;auto& r=tiles[i].real;
            auto mix=[f](float a,float b){return lround(a+(b-a)*f);};
            DWM_THUMBNAIL_PROPERTIES p{};p.dwFlags=DWM_TNP_RECTDESTINATION|DWM_TNP_VISIBLE|DWM_TNP_OPACITY;
            p.rcDestination={mix(r.left,b.x*k),mix(r.top,b.y*k),mix(r.right,(b.x+b.w)*k),mix(r.bottom,(b.y+b.h)*k)};p.fVisible=TRUE;p.opacity=255;
            DwmUpdateThumbnailProperties(h,&p);
        }
        if(moving)motion::frames.request();
    }
    bool moving=false;
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM a,LPARAM b);
    bool show(const vector<HWND>& windows,bool small,float scale,int sw,int sh,bool animate){
        if(!w){
            WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
            wc.lpszClassName=L"MacDesktop.Deck";wc.hCursor=LoadCursorW(nullptr,IDC_HAND);RegisterClassW(&wc);
            w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"MacDesktop Windows",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
        }
        if(!w)return false;
        hide();strip=small;chosen=0;k=scale;
        vector<float> aspects;
        for(auto h:windows)if(IsWindow(h)&&tiles.size()<(small?12u:30u)){
            wchar_t title[200]{};GetWindowTextW(h,title,200);RECT r{};
            Tile t{h,title,exeOf(h),{},{},bool(IsIconic(h))};GetWindowRect(h,&r);t.real=r;OffsetRect(&t.real,-screen::here.x,-screen::here.y);
            aspects.push_back(t.folded||IsRectEmpty(&r)?1.5f:clamp(float(r.right-r.left)/(r.bottom-r.top),.5f,2.6f));tiles.push_back(move(t));
        }
        if(tiles.empty()&&small)return false;
        float width=sw/k,height=sh/k;
        if(small){
            float sum=0;for(float a:aspects)sum+=a*140+24;
            width=min(width-80,max(260.f,sum+24));height=min(height-80,24+ceil(sum/max(1.f,width-24))*196);
        }
        auto boxes=small?spread(aspects,{24,22,width-48,height-38},24,34,150):spread(aspects,{50,64,width-100,height-110},34,38,height*.62f);
        for(size_t i=0;i<boxes.size();i++)tiles[i].box=boxes[i];
        int pw=lround(width*k),ph=lround(height*k),x=(sw-pw)/2,y=(sh-ph)/2,round=small?2:1;
        DwmSetWindowAttribute(w,33,&round,sizeof(round));
        image=make_unique<Canvas>(pw,ph);open=true;
        SetWindowPos(w,HWND_TOPMOST,x+screen::here.x,y+screen::here.y,pw,ph,SWP_NOACTIVATE);
        for(int i=int(tiles.size());i--;){ // the front window flies above the others
            HTHUMBNAIL h=nullptr;SIZE size{};
            if(tiles[i].folded||FAILED(DwmRegisterThumbnail(w,tiles[i].w,&h)))continue;
            if(FAILED(DwmQueryThumbnailSourceSize(h,&size))||size.cx<1||size.cy<1){DwmUnregisterThumbnail(h);continue;}
            pictures.push_back({h,i});
        }
        if(!small&&animate)fly.play(motion::now(),0,1,260);else fly.snap(1);
        moving=true;paint();frame(motion::now(),true);ShowWindow(w,SW_SHOWNOACTIVATE);return true;
    }
    void step(int by){if(!tiles.empty()){int n=int(tiles.size());chosen=((chosen+by)%n+n)%n;paint();}}
    // The nearest picture above or below.
    void climb(int by){
        if(tiles.empty())return;
        auto a=tiles[chosen].box;int best=-1;float least=1e9f;
        for(int i=0;i<int(tiles.size());i++){
            auto b=tiles[i].box;float dy=(b.y-a.y)*by;if(dy<1)continue;
            float away=dy*4+abs(b.x+b.w/2-a.x-a.w/2);if(away<least){least=away;best=i;}
        }
        if(best>=0){chosen=best;paint();}
    }
    void take(int i){
        if(i<0||i>=int(tiles.size())){hide();return;}
        HWND to=tiles[i].w;hide();if(choose&&IsWindow(to))choose(to);
    }
};
static Deck deck;
LRESULT CALLBACK Deck::proc(HWND hwnd,UINT msg,WPARAM a,LPARAM b){
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){
        PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);
        if(deck.image)BitBlt(dc,0,0,deck.image->width,deck.image->height,deck.image->dc,0,0,SRCCOPY);
        EndPaint(hwnd,&ps);return 0;
    }
    if(!deck.open)return DefWindowProcW(hwnd,msg,a,b);
    if(msg==WM_ACTIVATE&&LOWORD(a)==WA_INACTIVE&&!deck.strip){deck.hide();return 0;}
    float x=GET_X_LPARAM(b)/deck.k,y=GET_Y_LPARAM(b)/deck.k;
    if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE||msg==WM_LBUTTONUP){
        int id=msg==WM_MOUSELEAVE?-1:deck.hit(x,y);
        if(msg==WM_LBUTTONUP){
            if(id<1000){deck.take(id);return 0;}
            PostMessageW(deck.tiles[id-1000].w,WM_CLOSE,0,0);deck.hide();return 0;
        }
        if(msg==WM_MOUSEMOVE){TRACKMOUSEEVENT e{sizeof(e),TME_LEAVE,hwnd,0};TrackMouseEvent(&e);}
        if(id!=deck.hot){deck.hot=id;if(id>=0)deck.chosen=id%1000;deck.paint();}
        return 0;
    }
    if(msg==WM_KEYDOWN){
        if(a==VK_ESCAPE)deck.take(-1);
        else if(a==VK_RETURN||a==VK_SPACE)deck.take(deck.chosen);
        else if(a==VK_LEFT||a==VK_RIGHT||a==VK_TAB)deck.step(a==VK_LEFT||(a==VK_TAB&&GetKeyState(VK_SHIFT)<0)?-1:1);
        else if(a==VK_UP||a==VK_DOWN)deck.climb(a==VK_UP?-1:1);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,a,b);
}
// The pointer rests in a corner of the screen. It has to leave before the corner answers again.
struct Corners {
    int now=-1;
    bool done=false;
    double since=0;
    int look(POINT p,int sw,int sh,bool busy,double t){
        const bool left=p.x<=1,right=p.x>=sw-2,top=p.y<=1,low=p.y>=sh-2;
        int at=(left||right)&&(top||low)?(right?1:0)+(low?2:0):-1;
        if(at!=now){now=at;since=t;done=busy;return -1;}
        if(at<0||done)return -1;
        if(busy){done=true;return -1;} // something is being dragged through
        if(t-since<140)return -1;
        done=true;return at;
    }
};
static Corners corners;
static void toggleDesktop(){
    IShellDispatch4* shell=nullptr;
    if(SUCCEEDED(CoCreateInstance(CLSID_Shell,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&shell))))shell->ToggleDesktop();
    drop(shell);
}