#pragma once
#include <functional>
#include "effects.h"
// MacDesktop's own popup menus and questions. A menu is still described by an HMENU,
// only the window that shows it is ours.
namespace menu {
static function<void()> frame;      // keeps the other animations alive while a menu waits
static function<bool(POINT)> away;  // true when the pointer has reached another menu title
static float textWidth(const wstring& s,float size,int weight){
    IDWriteTextFormat* f=nullptr;IDWriteTextLayout* l=nullptr;DWRITE_TEXT_METRICS m{};
    if(SUCCEEDED(fonts->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT(weight),DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,size,localeName(),&f))&&
       SUCCEEDED(fonts->CreateTextLayout(s.c_str(),UINT32(s.size()),f,4000,100,&l)))l->GetMetrics(&m);
    drop(l);drop(f);return m.width;
}
static float scaleNow(){
    return min({screen::dpi()/96.f,screen::width()/760.f,screen::height()/420.f});
}
static void panel(Canvas& c,Box b,float r){
    bool dark=prefs.dark;
    c.shadow(b,r,.42f,1.25f);
    if(prefs.glass&&c.behind){frosted(c,b,r);return;}
    c.grad(b,r,dark?0x343542:0xfbfcff,dark?0x1d1e28:0xe9eef7,.985f,.98f,true);
    c.clipped(b,r,[&]{c.glow(b.x+b.w,b.y,b.w*.8f,min(b.h,190.f),accentColor(),dark?.17f:.11f);});
    c.box(b,r,white,dark?.22f:.85f,1);
}
struct Modal {
    static constexpr float pad=16;
    static inline Modal* open=nullptr;
    static inline double closed=-1000;
    HWND w=nullptr;
    motion::Layer layer;
    float k=1,width=0,height=0;
    float rise=-7; // where it slides from
    bool done=false,closeOnLeave=true,typing=false; // typing: characters are wanted as well as keys
    int result=0;
    virtual ~Modal()=default;
    virtual void draw(Canvas&)=0;
    virtual void event(UINT msg,WPARAM a,float x,float y)=0;
    void finish(int value){result=value;done=true;}
    void paint(){
        auto& c=*layer.image;c.begin();
        {Transform tr(c,at(0,0,k));draw(c);}
        if(c.end()){layer.dirty=true;layer.present(motion::now());}
    }
    // The rim of the glass shines where the pointer is.
    bool lit(float x,float y){
        if(!layer.image||!prefs.glass||!prefs.on[GlassLight])return false;
        layer.image->light={x*k,y*k,1,k};return true;
    }
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
        auto m=open;
        if(!m||m->w!=w||m->done)return DefWindowProcW(w,msg,a,b);
        if((msg==WM_ACTIVATE&&LOWORD(a)==WA_INACTIVE&&m->closeOnLeave)||msg==WM_CLOSE||msg==WM_CANCELMODE||
           (msg==WM_CAPTURECHANGED&&HWND(b)!=w&&m->closeOnLeave)){m->finish(0);return 0;}
        if((msg>=WM_MOUSEFIRST&&msg<=WM_MOUSELAST)||msg==WM_KEYDOWN||(msg==WM_CHAR&&m->typing)){
            m->event(msg,a,GET_X_LPARAM(b)/m->k,GET_Y_LPARAM(b)/m->k);return 0;
        }
        return DefWindowProcW(w,msg,a,b);
    }
    // x and y are the corner of the panel itself, the shadow lies outside it.
    int run(int x,int y,HWND blocked=nullptr){
        if(open)return 0;
        static ATOM type=[]{
            WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
            wc.lpszClassName=L"MacDesktop.Popup";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);return RegisterClassW(&wc);
        }();
        HWND before=GetForegroundWindow(),focus=GetFocus();
        w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TOPMOST,LPCWSTR(ULONG_PTR(type)),L"MacDesktop",WS_POPUP,
            0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!w)return 0;
        open=this;
        if(blocked)EnableWindow(blocked,FALSE);
        int p=lround(pad*k);
        layer.set(w,x-p,y-p,int(ceil((width+2*pad)*k)),int(ceil((height+2*pad)*k)));
        if(motion::now()-closed<60&&prefs.glass)DwmFlush(); // moving between the titles of the bar: the last menu is still on the screen
        backdrop(*layer.image,x-p,y-p);
        layer.dy=rise*k;layer.aim(true,motion::options.desktop?130:0);paint();
        SetForegroundWindow(w);SetFocus(w);
        if(closeOnLeave)SetCapture(w);
        HANDLE waits[]={stopEvent,motion::frames.timer};
        while(!done){
            // Without the frame timer or the stop event (tests) only messages are waited for.
            DWORD count=stopEvent&&motion::frames.timer?2:0;
            DWORD r=MsgWaitForMultipleObjectsEx(count,waits,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            if(r==WAIT_FAILED||(count&&r==WAIT_OBJECT_0))break;
            if(count&&r==WAIT_OBJECT_0+1){
                if(frame)frame();else motion::frames.pending=false;
                layer.present(motion::now());
            }
            MSG msg;
            for(int i=0;i<96&&!done&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);i++){
                if(msg.message==WM_QUIT){PostQuitMessage(int(msg.wParam));done=true;break;}
                TranslateMessage(&msg);DispatchMessageW(&msg);
            }
        }
        bool front=GetForegroundWindow()==w;
        done=true;open=nullptr;
        if(GetCapture()==w)ReleaseCapture();
        if(blocked)EnableWindow(blocked,TRUE);
        // After a choice the front place belongs to whatever the command opens.
        DWORD pid=0;GetWindowThreadProcessId(before,&pid);
        if(front&&before&&IsWindow(before)&&(!result||pid==GetCurrentProcessId())){
            SetForegroundWindow(before);if(focus&&IsWindow(focus))SetFocus(focus);
        }
        layer={};DestroyWindow(w);w=nullptr;closed=motion::now();
        return result;
    }
};
struct Row {
    int id=0;
    wstring text,keys;
    wchar_t glyph=0;
    bool checked=false,gray=false,line=false;
    float y=0,h=31;
};
struct Popup : Modal {
    vector<Row> rows;
    float total=0,scroll=0,startX=-1e6f,startY=0,lastX=0,lastY=0;
    bool glyphs=false,checks=false,armed=false;
    int hot=-1;
    void read(HMENU m){
        float text=0,keys=0;total=6;
        for(int i=0;i<GetMenuItemCount(m);i++){
            wchar_t buf[256]{};
            MENUITEMINFOW info{sizeof(info)};
            info.fMask=MIIM_FTYPE|MIIM_STATE|MIIM_ID|MIIM_DATA|MIIM_STRING;info.dwTypeData=buf;info.cch=255;
            if(!GetMenuItemInfoW(m,i,TRUE,&info))continue;
            Row r;r.id=int(info.wID);r.glyph=wchar_t(info.dwItemData);
            r.checked=info.fState&MFS_CHECKED;r.gray=info.fState&MFS_GRAYED;r.line=info.fType&MFT_SEPARATOR;
            r.text=buf;
            if(auto tab=r.text.find(L'\t');tab!=wstring::npos){r.keys=r.text.substr(tab+1);r.text.resize(tab);}
            if(r.line)r.h=11;
            glyphs|=r.glyph!=0;checks|=r.checked;
            text=max(text,textWidth(r.text,14,500));keys=max(keys,textWidth(r.keys,12.5f,450));
            r.y=total;total+=r.h;rows.push_back(r);
        }
        total+=6;
        width=clamp((glyphs?46.f:18.f)+text+(keys?keys+30:0)+(checks?34:0)+24,190.f,460.f);
        height=min(total,screen::height()/k-24);
    }
    int at(float x,float y)const{
        if(x<pad||y<pad||x>=pad+width||y>=pad+height)return -1;
        y+=scroll-pad;
        for(int i=0;i<int(rows.size());i++)if(!rows[i].line&&!rows[i].gray&&y>=rows[i].y&&y<rows[i].y+rows[i].h)return i;
        return -1;
    }
    void draw(Canvas& c)override{
        const Color fg=prefs.dark?0xf6f7fa:0x181925,muted=prefs.dark?0xaeb1c0:0x6a7082;
        Box b{pad,pad,width,height};
        panel(c,b,13);
        c.rt->PushAxisAlignedClip(Box{pad,pad+4,width,height-8}.rect(),D2D1_ANTIALIAS_MODE_ALIASED);
        for(int i=0;i<int(rows.size());i++){
            auto& r=rows[i];float y=pad+r.y-scroll;
            if(y+r.h<pad||y>pad+height)continue;
            if(r.line){c.line(pad+14,y+r.h/2,pad+width-14,y+r.h/2,1,fg,.13f);continue;}
            bool on=i==hot;float a=r.gray?.38f:1;
            if(on)c.grad({pad+6,y,width-12,r.h},8,accentColor(),accentColor(),.95f,.86f);
            if(r.glyph)c.sym(r.glyph,{pad+13,y,26,r.h},15,on?white:accentColor()==0x0978ed&&prefs.dark?0x58a9ff:fg,a);
            float x=pad+(glyphs?46:18),right=pad+width-16-(checks?26:0);
            c.text(r.text,{x,y,right-x,r.h},14,on?white:fg,500,0,a);
            if(!r.keys.empty())c.text(r.keys,{x,y,right-x,r.h},12.5f,on?white:muted,450,2,a*.95f);
            if(r.checked)c.sym(0xe73e,{pad+width-40,y,26,r.h},13,on?white:fg,a);
        }
        c.rt->PopAxisAlignedClip();
    }
    void show(int i){
        hot=i;
        if(i>=0){
            scroll=clamp(scroll,rows[i].y+rows[i].h+6-height,rows[i].y-6);
            scroll=clamp(scroll,0.f,max(0.f,total-height));
        }
        paint();
    }
    void step(int from,int by){
        for(int i=from;i>=0&&i<int(rows.size());i+=by)if(!rows[i].line&&!rows[i].gray){show(i);return;}
    }
    void event(UINT msg,WPARAM a,float x,float y)override{
        if(msg==WM_KEYDOWN){
            int n=int(rows.size());
            if(a==VK_ESCAPE)finish(0);
            else if(a==VK_RETURN&&hot>=0)finish(rows[hot].id);
            else if(a==VK_DOWN)step(hot+1,1);
            else if(a==VK_UP)step(hot<0?n-1:hot-1,-1);
            else if(a==VK_HOME)step(0,1);
            else if(a==VK_END)step(n-1,-1);
            return;
        }
        if(msg==WM_MOUSEWHEEL){
            scroll=clamp(scroll-GET_WHEEL_DELTA_WPARAM(a)*.5f,0.f,max(0.f,total-height));paint();return;
        }
        int i=at(x,y);
        bool inside=x>=pad&&y>=pad&&x<pad+width&&y<pad+height;
        if(msg==WM_MOUSEMOVE){
            // Windows repeats the last position after a repaint. That is not a move.
            if(startX==-1e6f){startX=lastX=x;startY=lastY=y;return;}
            if(x==lastX&&y==lastY)return;
            lastX=x;lastY=y;
            // The release that belongs to the opening click must not choose anything.
            if(abs(x-startX)+abs(y-startY)>7)armed=true;
            POINT p{};
            if(!inside&&away&&screen::pointer(&p)&&away(p)){finish(0);return;}
            const bool shine=lit(x,y);
            if(i!=hot&&(i>=0||inside)){hot=i;paint();}else if(shine)paint();
        }else if(msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN){
            if(!inside)finish(0);else armed=true;
        }else if((msg==WM_LBUTTONUP||msg==WM_RBUTTONUP)&&armed&&i>=0)finish(rows[i].id);
    }
};
static void add(HMENU m,int id,const wchar_t* title,wchar_t glyph=0,UINT flags=0){
    AppendMenuW(m,MF_STRING|flags,id,title);
    MENUITEMINFOW info{sizeof(info)};info.fMask=MIIM_DATA;info.dwItemData=glyph;
    SetMenuItemInfoW(m,GetMenuItemCount(m)-1,TRUE,&info);
}
// Replaces TrackPopupMenu. Returns the chosen command or zero.
static int track(HMENU m,int x,int y,bool above=false){
    if(Modal::open||GetMenuItemCount(m)<1)return 0;
    Popup p;p.k=scaleNow();p.read(m);
    int w=lround(p.width*p.k),h=lround(p.height*p.k);
    RECT all=screen::around(POINT{x,y});const int left=all.left+6,top=all.top+6,low=all.bottom-6;
    if(above||y+h>low)y=y-h>=top?y-h:max(top,low-h);
    return p.run(clamp(x,left,max(left,int(all.right)-w-6)),y);
}
struct Question : Modal {
    wstring title;
    vector<wstring> lines,choices;
    wchar_t glyph=0;
    bool danger=false;
    int hot=-1,focus=0;
    Box button(int i)const{
        float gap=10,w=(width-48-gap*(choices.size()-1))/choices.size();
        return {pad+24+i*(w+gap),pad+height-60,w,38};
    }
    void draw(Canvas& c)override{
        const Color fg=prefs.dark?0xf6f7fa:0x181925,muted=prefs.dark?0xc3c6d4:0x555b6e,tone=danger?0xe5484d:accentColor();
        panel(c,{pad,pad,width,height},22);
        c.dot(pad+width/2,pad+50,26,tone,.18f);c.sym(glyph,{pad+width/2-26,pad+24,52,52},25,danger?0xff6b6f:prefs.dark?white:tone);
        c.text(title,{pad+20,pad+82,width-40,30},18,fg,650,1);
        for(size_t i=0;i<lines.size();i++)c.text(lines[i],{pad+20,pad+116+22.f*i,width-40,22},13.5f,muted,450,1);
        for(int i=0;i<int(choices.size());i++){
            Box b=button(i);bool main=i==0;
            if(main)c.grad(b,11,tone,tone,1,.88f);else c.box(b,11,fg,.10f);
            if(hot==i)c.box(b,11,main?white:fg,.13f);
            if(focus==i)c.box({b.x-2,b.y-2,b.w+4,b.h+4},13,main?white:fg,.45f,1.4f);
            c.text(choices[i],b,14,main?white:fg,600,1);
        }
    }
    void event(UINT msg,WPARAM a,float x,float y)override{
        int n=int(choices.size());
        if(msg==WM_KEYDOWN){
            if(a==VK_ESCAPE)finish(0);
            else if(a==VK_RETURN||a==VK_SPACE)finish(focus+1);
            else if(a==VK_TAB||a==VK_RIGHT||a==VK_LEFT){focus=(focus+(a==VK_LEFT?n-1:1))%n;paint();}
            return;
        }
        int i=-1;for(int j=0;j<n;j++)if(button(j).has(x,y))i=j;
        if(i!=hot){hot=i;paint();}
        if(msg==WM_LBUTTONUP&&i>=0)finish(i+1);
    }
};
// One line of text. The hint tells what may be written.
struct Prompt : Modal {
    wstring title,hint,text;
    int hot=-1;
    Box button(int i)const{return {pad+24+i*(width-38)/2,pad+height-58,(width-58)/2,38};}
    void draw(Canvas& c)override{
        const Color fg=prefs.dark?0xf6f7fa:0x181925,muted=prefs.dark?0xaeb1c0:0x6a7082,tone=accentColor();
        panel(c,{pad,pad,width,height},22);
        c.text(title,{pad+24,pad+16,width-48,32},18,fg,650);
        c.text(hint,{pad+24,pad+46,width-48,24},13,muted,450);
        Box field{pad+24,pad+80,width-48,40};
        c.box(field,11,prefs.dark?0x16171f:0xffffff,.9f);c.box(field,11,tone,.8f,1.5f);
        c.typed(text,{field.x+14,field.y,field.w-28,field.h},15,fg,tone,500);
        const wchar_t* names[]={ru(L"Готово"),ru(L"Отмена")};
        for(int i=0;i<2;i++){
            Box b=button(i);if(i)c.box(b,11,fg,.10f);else c.grad(b,11,tone,tone,1,.88f);
            if(hot==i)c.box(b,11,i?fg:white,.13f);
            c.text(names[i],b,14,i?fg:white,600,1);
        }
    }
    void event(UINT msg,WPARAM a,float x,float y)override{
        if(msg==WM_CHAR){
            if(a==8){if(!text.empty())text.pop_back();}
            else if(a==22&&OpenClipboard(w)){
                if(auto h=GetClipboardData(CF_UNICODETEXT))if(auto p=static_cast<const wchar_t*>(GlobalLock(h))){
                    for(;*p&&*p!=L'\r'&&*p!=L'\n'&&text.size()<200;p++)text+=*p<32?L' ':*p;
                    GlobalUnlock(h);
                }
                CloseClipboard();
            }else if(a>=32&&a!=127&&text.size()<200)text+=wchar_t(a);
            paint();return;
        }
        if(msg==WM_KEYDOWN){if(a==VK_ESCAPE)finish(0);else if(a==VK_RETURN)finish(1);return;}
        int i=button(0).has(x,y)?0:button(1).has(x,y)?1:-1;
        if(i!=hot){hot=i;paint();}
        if(msg==WM_LBUTTONUP&&i>=0)finish(i?0:1);
    }
};
// False for Esc, "Отмена" and an empty line.
static bool prompt(HWND owner,const wstring& title,const wstring& hint,wstring& text){
    if(Modal::open)return false;
    Prompt p;p.k=scaleNow();p.title=title;p.hint=hint;p.text=text;p.typing=true;p.closeOnLeave=false;
    p.width=max(440.f,max(textWidth(title,18,650),textWidth(hint,13,450))+50);p.height=196;
    RECT all=screen::around(owner);
    if(p.run(all.left+int(all.right-all.left-p.width*p.k)/2,all.top+int(all.bottom-all.top-p.height*p.k)*2/5,owner)!=1)return false;
    size_t from=p.text.find_first_not_of(L' '),to=p.text.find_last_not_of(L' ');
    if(from==wstring::npos)return false;
    text=p.text.substr(from,to-from+1);return true;
}
// Returns the number of the button from one, or zero for Esc. The first button acts,
// but a dangerous question starts on the last one.
static int ask(HWND owner,const wstring& title,const wstring& text,vector<wstring> choices,wchar_t glyph=0xe946,bool danger=false){
    if(Modal::open)return 0;
    Question q;q.k=scaleNow();q.title=title;q.choices=move(choices);q.glyph=glyph;q.danger=danger;q.closeOnLeave=false;
    q.focus=danger?int(q.choices.size())-1:0;q.width=max(420.f,textWidth(title,18,650)+60);
    for(size_t at=0;at<text.size();){
        size_t end=min(text.find(L'\n',at),text.size());
        while(textWidth(text.substr(at,end-at),13.5f,450)>q.width-50){
            size_t space=text.rfind(L' ',end-1);
            if(space==wstring::npos||space<=at){if(language()!=Zh)break;end--;continue;} // Chinese has no spaces
            end=space;
        }
        q.lines.push_back(text.substr(at,end-at));at=end+(end<text.size()&&iswspace(text[end])?1:0);
    }
    q.height=196+22.f*q.lines.size();
    RECT all=screen::around(owner);
    return q.run(all.left+int(all.right-all.left-q.width*q.k)/2,all.top+int(all.bottom-all.top-q.height*q.k)*2/5,owner);
}
}
