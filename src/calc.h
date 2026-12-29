#pragma once
#include "menu.h"
// The calculator: arithmetic with the usual precedence, and a small window that looks like the iPhone one.
namespace calc {
enum Key {Comma=10,Clear,Negate,Percent,Back,Copy,Paste,Forget,Divide=20,Multiply,Subtract,Add,Equal,
    Power,Close=30,Minimize,Zoom,More,History,Wide,Square=40,Cube,Invert,Root,Root3,Exp,Ten,Ln,Lg,Factorial,Pi,Sin,Cos,Tan,Euler,Asin,Acos,Atan,Degrees,Row=100};
struct Engine {
    vector<double> nums;
    vector<int> ops;
    double now=0,lastValue=0;
    int lastOp=0;
    wstring entry,done; // digits being typed, and the expression behind the shown result
    bool waiting=false,error=false; // waiting: an operator was pressed, its number was not
    static double apply(double a,int op,double b){
        if(op==Multiply)return a*b;
        if(op==Divide)return a/b;
        if(op==Power)return pow(a,b);
        double r=op==Add?a+b:a-b;
        // What binary fractions leave of a zero, as in 0,1 + 0,2 - 0,3.
        return fabs(r)<fabs(a)*1e-15?0:r;
    }
    static double evaluate(vector<double> n,vector<int> o){
        for(size_t i=o.size();i-->0;)if(o[i]==Power){n[i]=apply(n[i],Power,n[i+1]);n.erase(n.begin()+i+1);o.erase(o.begin()+i);} // 2^3^2 is 2^9
        vector<int> rest;size_t at=0;
        for(size_t i=0;i<o.size();i++){
            if(o[i]==Multiply||o[i]==Divide)n[at]=apply(n[at],o[i],n[i+1]);
            else {rest.push_back(o[i]);n[++at]=n[i+1];}
        }
        for(size_t i=0;i<rest.size();i++)n[0]=apply(n[0],rest[i],n[i+1]);
        return n[0];
    }
    // 573,495.25: commas between the groups of three, as in the picture the user chose.
    static wstring pretty(wstring s){
        size_t from=s.starts_with(L"-"),end=min(s.find_first_of(L".e"),s.size());
        for(int i=int(end)-3;i>int(from);i-=3)s.insert(i,1,L',');
        return s;
    }
    static wstring plain(double v){
        char buf[40];snprintf(buf,sizeof(buf),"%.15g",v==0?0.:v);
        return wstring(buf,buf+strlen(buf));
    }
    wstring shown()const{return error?ru(L"Ошибка"):pretty(entry.empty()?plain(now):entry);}
    wstring line()const{
        if(!done.empty())return done;
        wstring out;
        for(size_t i=0;i<ops.size();i++)out+=pretty(plain(nums[i]))+sign(ops[i]);
        return out;
    }
    static wchar_t sign(int op){return op==Add?L'+':op==Subtract?L'−':op==Multiply?L'×':op==Power?L'^':L'÷';}
    bool degrees=true;
    // The keys of the engineering part. They act on the number on the screen at once.
    void function(int key){
        if(key==Degrees){degrees=!degrees;return;}
        if(error)*this=Engine{};
        const double pi=acos(-1),turn=degrees?pi/180:1,x=now;double v=x;
        auto clean=[](double a){return fabs(a)<1e-15?0:a;};
        switch(key){
        case Square:v=x*x;break;case Cube:v=x*x*x;break;case Invert:v=1/x;break;
        case Root:v=sqrt(x);break;case Root3:v=cbrt(x);break;case Exp:v=exp(x);break;case Ten:v=pow(10,x);break;
        case Ln:v=log(x);break;case Lg:v=log10(x);break;
        case Factorial:v=x<0||x!=floor(x)?NAN:x>170?INFINITY:round(tgamma(x+1));break;
        case Pi:v=pi;break;case Euler:v=exp(1);break;
        case Sin:v=clean(sin(x*turn));break;case Cos:v=clean(cos(x*turn));break;
        case Tan:v=fabs(cos(x*turn))<1e-15?NAN:clean(tan(x*turn));break;
        case Asin:v=asin(x)/turn;break;case Acos:v=acos(x)/turn;break;case Atan:v=atan(x)/turn;break;
        default:return;
        }
        // Nothing is hidden behind the last digits: sin 30 is a half.
        if(isfinite(v)&&key>=Sin&&key!=Euler){double near15=round(v*1e14)/1e14;if(fabs(near15-v)<4e-15)v=near15;}
        take(v);
    }
    bool clearsEntry()const{return !entry.empty()&&entry!=L"0"&&!error;}
    void take(double v){now=v;entry.clear();done.clear();waiting=false;if(!isfinite(now))error=true;}
    void typed(){now=wcstod(entry.c_str(),nullptr);done.clear();waiting=false;}
    void press(int key){
        if(key==Clear){
            if(clearsEntry()){bool pending=!ops.empty();take(0);waiting=pending;}
            else *this=Engine{};
            return;
        }
        if(error){if(key>Comma)return;*this=Engine{};}
        if(key<=Comma){
            if(key==Comma){if(entry.empty())entry=L"0";if(entry.find(L'.')==wstring::npos)entry+=L'.';}
            else if(count_if(entry.begin(),entry.end(),iswdigit)<15){
                if(entry==L"0"||entry==L"-0")entry.pop_back();
                entry+=wchar_t(L'0'+key);
            }
            typed();
        }else if(key==Back){
            if(entry.empty())return;
            entry.pop_back();if(entry.empty()||entry==L"-")entry=L"0";
            typed();
        }else if(key==Negate){
            if(entry.empty()&&(waiting||now==0))entry=L"0";
            if(entry.empty())take(-now);
            else {if(entry[0]==L'-')entry.erase(0,1);else entry.insert(0,1,L'-');typed();}
        }else if(key==Percent){
            // 200 + 10 % means ten percent of 200.
            bool part=!ops.empty()&&(ops.back()==Add||ops.back()==Subtract);
            take(now/100*(part?evaluate(nums,{ops.begin(),ops.end()-1}):1));
        }else if(key==Equal){
            if(ops.empty()){
                if(!lastOp)return;
                nums={now};ops={lastOp};now=lastValue; // = again repeats the last step
            }
            lastOp=ops.back();lastValue=now;nums.push_back(now);
            done.clear();wstring text=line()+pretty(plain(now));
            double result=evaluate(nums,ops);
            nums.clear();ops.clear();take(result);done=text;
        }else if((key>=Divide&&key<=Add)||key==Power){
            if(waiting&&!ops.empty()){ops.back()=key;return;}
            nums.push_back(now);ops.push_back(key);entry.clear();done.clear();waiting=true;
        }
    }
    // A number in either notation, with or without spaces between the groups.
    bool paste(wstring s){
        erase_if(s,[](wchar_t ch){return iswspace(ch)||ch==0xa0||ch==0x202f;});
        // Commas before a point, or several of them, only separate groups. A single one is the decimal comma.
        if(auto comma=s.find(L',');comma!=wstring::npos&&(s.find(L'.',comma)!=wstring::npos||s.find(L',',comma+1)!=wstring::npos))
            erase(s,L',');
        for(auto& ch:s)if(ch==L',')ch=L'.';else if(ch==L'−')ch=L'-';
        if(s.empty()||s.size()>40||s.find_first_not_of(L"0123456789.-+eE")!=wstring::npos)return false;
        wchar_t* end=nullptr;double v=wcstod(s.c_str(),&end);
        if(*end||!isfinite(v))return false;
        if(error)*this=Engine{};
        take(v);return true;
    }
};
struct Window {
    static constexpr float width=290,height=536;
    static constexpr auto face=L"Segoe UI Variable Display";
    HWND w=nullptr;
    Engine sum;
    unique_ptr<Canvas> image;
    int hot=-1,held=-1,flash=-1; // flash: a key of the keyboard lights its button up
    float k=1;
    motion::Tween down[5][4]; // a pressed button lights up at once and fades back slowly
    bool moving=false;
    vector<pair<wstring,double>> past; // newest first, kept until MacDesktop exits
    bool listing=false;                // the history covers the buttons
    int scroll=0;
    static constexpr int most=50,rows=8;
    static constexpr int keys[5][4]={{Clear,Negate,Percent,Divide},{7,8,9,Multiply},{4,5,6,Subtract},{1,2,3,Add},{More,0,Comma,Equal}};
    static Box button(int row,int col){return {11.5f+col*68,187.f+row*68,63,63};}
    static constexpr float wideBy=272;
    static inline bool wide=false; // the engineering part on the right
    static float full(){return width+(wide?wideBy:0);}
    static constexpr int extra[5][4]={{Square,Cube,Power,Invert},{Root,Root3,Exp,Ten},{Ln,Lg,Factorial,Pi},{Sin,Cos,Tan,Euler},{Asin,Acos,Atan,Degrees}};
    static Box row(int i){return {8,70.f+i*57,width-16,55};}
    static int hit(float x,float y){
        for(int i=0;i<3;i++)if(Box{13.f+i*21,11,20,22}.has(x,y))return Close+i;
        if(Box{6,38,32,28}.has(x,y))return History;
        for(int r=0;r<5;r++)for(int c=0;c<4;c++){
            Box b=button(r,c);
            if(hypot(x-b.x-b.w/2,y-b.y-b.h/2)<=33)return keys[r][c];
        }
        return -1;
    }
    int over(float x,float y)const{
        int id=hit(x,y);
        if(wide&&x>width)for(int r=0;r<5;r++)for(int c=0;c<4;c++){Box b=button(r,c+4);if(hypot(x-b.x-b.w/2,y-b.y-b.h/2)<=33)return extra[r][c];}
        if(!listing||(id>=Close&&id<More)||id==History)return id;
        for(int i=0;i<rows&&scroll+i<int(past.size());i++)if(row(i).has(x,y))return Row+scroll+i;
        return -1;
    }
    void settle(double t){
        for(int r=0;r<5;r++)for(int j=0;j<4;j++){
            int id=keys[r][j];bool pressed=(held==id&&hot==id)||flash==id;
            down[r][j].aim(t,pressed,motion::options.panels&&!pressed?260:0);
        }
        moving=true;motion::frames.request();
    }
    void redraw(){settle(motion::now());if(w)InvalidateRect(w,nullptr,FALSE);}
    void frame(double t){
        if(!w||!moving||IsIconic(w))return;
        moving=false;
        for(auto& line:down)for(auto& key:line)moving|=key.active(t);
        InvalidateRect(w,nullptr,FALSE);
        if(moving)motion::frames.request();
    }
    // The iPhone calculator: black, flat and always dark.
    void paint(Canvas& c,double t=motion::now())const{
        const Color orange=0xff9f0a,gray=0x95949a;
        c.box({0,0,full(),height},0,0);
        if(wide)for(int r=0;r<5;r++)for(int j=0;j<4;j++){
            static const wchar_t* signs[]={L"x²",L"x³",L"1/x",L"√x",L"∛x",L"eˣ",L"10ˣ",L"ln",L"lg",L"n!",L"π",L"sin",L"cos",L"tan",L"e",L"asin",L"acos",L"atan"};
            int id=extra[r][j];Box b=button(r,j+4);bool lit=held==id&&hot==id,waits=id==Power&&sum.waiting&&!sum.ops.empty()&&sum.ops.back()==Power;
            c.dot(b.x+b.w/2,b.y+b.h/2,b.w/2,waits?white:0x1c1c1e);if(lit||hot==id)c.dot(b.x+b.w/2,b.y+b.h/2,b.w/2,white,lit?.3f:.07f);
            c.text(id==Power?L"xʸ":id==Degrees?(sum.degrees?ru(L"град"):ru(L"рад")):signs[id-Square],{b.x,b.y-1,b.w,b.h},id>=Asin?16.f:19.f,waits?0:id==Degrees?orange:white,400,1,1,face);
        }
        const Color dots[]={0xff5e57,0xffbd2e,0x3a3a3c};
        for(int i=0;i<3;i++){
            float x=23+i*21.f;
            c.dot(x,22,6.5f,dots[i]);
            if(i<2&&hot>=Close&&hot<=Zoom)c.sym(i?0xe921:0xe8bb,{x-9,13,18,18},8,0x302821);
        }
        for(int i=0;i<3;i++){
            float y=46.5f+i*5.5f,a=hot==History?.7f:1;
            c.dot(14,y,1.2f,orange,a);c.line(18.5f,y,28.5f,y,1.7f,orange,a);
        }
        if(listing){
            c.text(ru(L"История"),{44,38,width-88,28},16,white,600,1,1,face);
            if(past.empty())c.text(ru(L"Здесь появятся вычисления"),{0,230,width,30},15,gray,400,1,1,face);
            for(int i=0;i<rows&&scroll+i<int(past.size());i++){
                Box b=row(i);auto& [text,value]=past[scroll+i];
                if(hot==Row+scroll+i)c.box(b,12,0x1c1c1e);
                c.text(text,{b.x+10,b.y+4,b.w-20,20},14,gray,400,2,1,face);
                c.text(Engine::pretty(Engine::plain(value)),{b.x+10,b.y+22,b.w-20,30},22,white,400,2,1,face);
                if(i)c.line(b.x+10,b.y-1,b.x+b.w-10,b.y-1,.7f,0x38383a);
            }
            return;
        }
        // Long text shrinks; the end of a long expression matters more than its beginning.
        const float space=full()-26;
        auto line=sum.line();float small=24;
        while(small>17&&Canvas::textWidth(line,small,400,face)>space)small--;
        while(line.size()>4&&Canvas::textWidth(line,small,400,face)>space)line=L"…"+line.substr(line[0]==L'…'?2:1);
        c.text(line,{10,86,full()-22,34},small,gray,400,2,1,face);
        auto value=sum.shown();float size=56;
        while(size>16&&Canvas::textWidth(value,size,350,face)>space)size-=2;
        c.text(value,{4,111,full()-16,72},size,white,350,2,1,face);
        for(int r=0;r<5;r++)for(int j=0;j<4;j++){
            int id=keys[r][j];Box b=button(r,j);float x=b.x+b.w/2,y=b.y+b.h/2;
            bool op=j==3,wait=op&&sum.waiting&&!sum.ops.empty()&&sum.ops.back()==id;
            Color fill=wait?white:op?orange:r==0?0x5c5b60:0x2a2a2c,text=wait?orange:white;
            c.dot(x,y,b.w/2,fill);
            if(float lit=max(.34f*down[r][j].value(t),hot==id?.07f:0.f);lit>0)c.dot(x,y,b.w/2,wait?0:white,lit);
            auto stroke=[&](float x1,float y1,float x2,float y2,float pen=2.6f){c.line(x+x1,y+y1,x+x2,y+y2,pen,text);};
            switch(id){
            case Add:stroke(-9.5f,0,9.5f,0);stroke(0,-9.5f,0,9.5f);break;
            case Subtract:stroke(-9.5f,0,9.5f,0);break;
            case Multiply:stroke(-7,-7,7,7);stroke(-7,7,7,-7);break;
            case Divide:stroke(-9.5f,0,9.5f,0);c.dot(x,y-7.5f,2.1f,text);c.dot(x,y+7.5f,2.1f,text);break;
            case Equal:stroke(-8,-3.8f,8,-3.8f);stroke(-8,3.8f,8,3.8f);break;
            case Negate:stroke(-9.5f,-5,-2.5f,-5,1.7f);stroke(-6,-8.5f,-6,-1.5f,1.7f);stroke(4,-9,-4,9,1.7f);stroke(3,6.5f,10,6.5f,1.7f);break;
            case More:
                c.box({x-9,y-12.5f,18,25},3.5f,text);c.box({x-6,y-9.5f,12,5},1.2f,fill);
                for(int n=0;n<9;n++)c.dot(x-4.6f+n%3*4.6f,y-.6f+n/3*4.4f,1.3f,fill);
                break;
            default:
                c.text(id==Clear?(sum.clearsEntry()?L"C":L"AC"):id==Percent?L"%":id==Comma?L".":to_wstring(id),
                    {b.x,b.y-(id==Comma?3.f:1.f),b.w,b.h},r==0?25:28,text,400,1,1,face);
            }
        }
    }
    void more(){
        HMENU m=CreatePopupMenu();
        menu::add(m,Copy,ru(L"Копировать\tCtrl+C"),0xe8c8);menu::add(m,Paste,ru(L"Вставить\tCtrl+V"),0xe77f);
        menu::add(m,Back,ru(L"Стереть цифру\tBackspace"),0xe750,sum.entry.empty()?MF_GRAYED:0);
        menu::add(m,Wide,ru(L"Инженерный"),0xe8ef,wide?MF_CHECKED:0);
        menu::add(m,Forget,ru(L"Очистить историю"),0xe74d,past.empty()?MF_GRAYED:0);
        Box b=button(4,0);POINT p{lround((b.x+b.w/2)*k),lround(b.y*k)};ClientToScreen(w,&p);
        int id=menu::track(m,p.x-screen::here.x,p.y-screen::here.y);DestroyMenu(m);
        if(w&&id)act(id);
    }
    void clipboard(bool copy){
        if(!OpenClipboard(w)){MessageBeep(MB_ICONEXCLAMATION);return;}
        if(copy){
            auto s=sum.entry.empty()?Engine::plain(sum.now):sum.entry;
            if(!dotted())replace(s.begin(),s.end(),L'.',L','); // what Russian programs read as a number
            auto data=sum.error?nullptr:GlobalAlloc(GMEM_MOVEABLE,(s.size()+1)*2);
            if(data){
                memcpy(GlobalLock(data),s.c_str(),(s.size()+1)*2);GlobalUnlock(data);
                EmptyClipboard();if(!SetClipboardData(CF_UNICODETEXT,data))GlobalFree(data);
            }
        }else{
            wstring s;
            if(auto data=GetClipboardData(CF_UNICODETEXT))if(auto p=(const wchar_t*)GlobalLock(data)){
                s.assign(p,wcsnlen(p,min<size_t>(GlobalSize(data)/2,200)));GlobalUnlock(data);
            }
            if(!sum.paste(s))MessageBeep(MB_ICONEXCLAMATION);
        }
        CloseClipboard();redraw();
    }
    void act(int id){
        if(id==Close){SendMessageW(w,WM_CLOSE,0,0);return;}
        if(id==Minimize){ShowWindow(w,SW_MINIMIZE);return;}
        if(id==More){more();return;}
        if(id==Wide){
            wide=!wide;RECT r{};GetWindowRect(w,&r);MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m);
            int to=lround(full()*k);image.reset();
            SetWindowPos(w,nullptr,max<int>(m.rcWork.left,min<int>(r.left,m.rcWork.right-to)),r.top,to,r.bottom-r.top,SWP_NOZORDER);redraw();return;
        }
        if(id>=Square&&id<=Degrees){listing=false;sum.function(id);redraw();return;}
        if(id==Power){listing=false;sum.press(id);redraw();return;}
        if(id==History){listing=!listing;scroll=0;hot=-1;redraw();return;}
        if(id>=Row){if(id-Row<int(past.size()))sum.take(past[id-Row].second);listing=false;hot=-1;redraw();return;}
        if(id<0||id>=Close)return;
        bool closing=exchange(listing,false);
        if(id==Copy||id==Paste){clipboard(id==Copy);return;}
        if(id==Forget){past.clear();redraw();return;}
        if(closing&&id==Clear){redraw();return;} // Esc only leaves the history
        sum.press(id);
        if(id==Equal&&!sum.done.empty()&&!sum.error){
            past.insert(past.begin(),{sum.done,sum.now});if(past.size()>most)past.pop_back();
        }
        redraw();
    }
    static int typedKey(wchar_t ch){
        if(ch>=L'0'&&ch<=L'9')return ch-L'0';
        switch(ch){
        case L',':case L'.':return Comma;
        case L'+':return Add;
        case L'-':case L'−':return Subtract;
        case L'*':case L'×':return Multiply;
        case L'/':case L':':case L'÷':return Divide;
        case L'=':case L'\r':return Equal;
        case L'%':return Percent;
        case L'^':return Power;
        case L'\b':return Back;
        case 27:return Clear;
        case 3:return Copy;
        case 22:return Paste;
        case 23:return Close; // Ctrl+W
        }
        return -1;
    }
    void type(int id){
        if(id<0)return;
        if(id<Close){flash=id;SetTimer(w,1,110,nullptr);}
        act(id);
    }
    LRESULT event(UINT msg,WPARAM a,LPARAM b){
        auto at=[&]{return over(GET_X_LPARAM(b)/k,GET_Y_LPARAM(b)/k);};
        switch(msg){
        case WM_NCCALCSIZE:return 0;
        case WM_NCHITTEST:{
            POINT p{GET_X_LPARAM(b),GET_Y_LPARAM(b)};ScreenToClient(w,&p);
            return over(p.x/k,p.y/k)<0?HTCAPTION:HTCLIENT;}
        case WM_ERASEBKGND:return 1;
        case WM_DPICHANGED:{
            auto r=(RECT*)b;SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER);return 0;}
        case WM_SIZE:if(a==SIZE_MINIMIZED)image.reset();else redraw();return 0;
        case WM_PAINT:{
            PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);
            if(r.right>1&&r.bottom>1&&!IsIconic(w)){
                k=r.right/full();
                if(!image||image->width!=r.right||image->height!=r.bottom)image=make_unique<Canvas>(r.right,r.bottom);
                auto& c=*image;c.begin();
                {Transform tr(c,::at(0,0,k));paint(c);}
                if(c.end())BitBlt(dc,0,0,r.right,r.bottom,c.dc,0,0,SRCCOPY);
            }
            EndPaint(w,&ps);return 0;}
        case WM_MOUSEMOVE:{
            if(int id=at();id!=hot){hot=id;redraw();}
            TRACKMOUSEEVENT watch{sizeof(watch),TME_LEAVE,w,0};TrackMouseEvent(&watch);return 0;}
        case WM_MOUSELEAVE:hot=-1;redraw();return 0;
        case WM_LBUTTONDOWN:held=hot=at();SetCapture(w);redraw();return 0;
        case WM_LBUTTONUP:{
            int id=held;held=-1;if(GetCapture()==w)ReleaseCapture();
            redraw();if(id>=0&&id==at())act(id);return 0;}
        case WM_CAPTURECHANGED:if(held>=0){held=-1;redraw();}return 0;
        case WM_CHAR:type(typedKey(wchar_t(a)));return 0;
        case WM_MOUSEWHEEL:
            if(listing){scroll=clamp(scroll-GET_WHEEL_DELTA_WPARAM(a)/WHEEL_DELTA,0,max(0,int(past.size())-rows));hot=-1;redraw();}
            return 0;
        case WM_KEYDOWN:
            if(a==VK_DELETE)type(Clear);
            else if(a==VK_F9)type(Negate);
            else break;
            return 0;
        case WM_TIMER:KillTimer(w,1);flash=-1;redraw();return 0;
        }
        return DefWindowProcW(w,msg,a,b);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM a,LPARAM b){
        if(msg==WM_NCCREATE){
            auto self=(Window*)((CREATESTRUCTW*)b)->lpCreateParams;
            self->w=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(self));
        }
        auto self=(Window*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
        if(!self)return DefWindowProcW(hwnd,msg,a,b);
        auto result=self->event(msg,a,b);
        if(msg==WM_NCDESTROY){
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);auto kept=move(self->past);*self=Window{};self->past=move(kept);
        }
        return result;
    }
    void show(){
        if(w){ShowWindow(w,IsIconic(w)?SW_RESTORE:SW_SHOW);SetForegroundWindow(w);return;}
        WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpszClassName=L"MacDesktop.Calculator";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(10));RegisterClassW(&wc);
        RECT desk=screen::work();
        float scale=min(screen::dpi()/96.f,(desk.bottom-desk.top)/(height+40));
        int x=lround(full()*scale),y=lround(height*scale);
        if(!CreateWindowExW(0,wc.lpszClassName,ru(L"Калькулятор"),WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
            (desk.left+desk.right-x)/2,(desk.top+desk.bottom-y)/2,x,y,nullptr,nullptr,wc.hInstance,this)){
            warn(ru(L"Не удалось открыть калькулятор."));return;
        }
        int round=2;DwmSetWindowAttribute(w,33,&round,sizeof(round));
        ShowWindow(w,SW_SHOW);UpdateWindow(w);SetForegroundWindow(w);
    }
};
static Window window;
}