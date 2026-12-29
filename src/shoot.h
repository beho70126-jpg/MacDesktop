#pragma once
#include "menu.h"
// A piece of the screen with arrows and hidden places, and the pipette. The screen stands still meanwhile.
struct Shooter : menu::Modal {
    enum Tool {Choose,Arrow,Hide,Undo,Text,Copy,Save,Quit,Buttons};
    struct Mark {int kind;float x0,y0,x1,y1;};
    shared_ptr<Shot> shot;
    bool picking=false,drawing=false;
    Box area{};
    vector<Mark> marks;
    int tool=Choose,hot=-1;
    Point from{},pos{-100,-100};
    ID2D1Bitmap* image=nullptr;
    ~Shooter(){drop(image);}
    static Box span(Point a,Point b){return {min(a.x,b.x),min(a.y,b.y),abs(a.x-b.x),abs(a.y-b.y)};}
    static ID2D1Bitmap* bitmap(Canvas& c,const Shot& s){
        ID2D1Bitmap* out=nullptr;
        c.rt->CreateBitmap(D2D1::SizeU(s.w,s.h),s.px.data(),s.w*4,D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE)),&out);
        return out;
    }
    unsigned colourAt(float x,float y)const{
        int a=clamp(int(x)-shot->x,0,shot->w-1),b=clamp(int(y)-shot->y,0,shot->h-1);return shot->px[size_t(b)*shot->w+a]&0xffffff;
    }
    void mark(Canvas& c,const Mark& m)const{
        if(m.kind==Arrow){
            float dx=m.x1-m.x0,dy=m.y1-m.y0,len=hypotf(dx,dy);if(len<6)return;
            dx/=len;dy/=len;float head=min(26.f,len*.45f);
            for(int j=0;j<2;j++){
                float o=j?0:1.5f;Color tone=j?0xff3b30:0;float a=j?1:.25f;
                c.line(m.x0,m.y0+o,m.x1,m.y1+o,5,tone,a);
                c.line(m.x1,m.y1+o,m.x1-dx*head-dy*head*.6f,m.y1-dy*head+dx*head*.6f+o,5,tone,a);
                c.line(m.x1,m.y1+o,m.x1-dx*head+dy*head*.6f,m.y1-dy*head-dx*head*.6f+o,5,tone,a);
            }
            return;
        }
        // Big squares of one colour: what stood there cannot be brought back.
        Box b=span({m.x0,m.y0},{m.x1,m.y1});const float cell=max(12.f,max(b.w,b.h)/60);
        for(float y=b.y;y<b.y+b.h;y+=cell)for(float x=b.x;x<b.x+b.w;x+=cell){
            unsigned sum[3]{};
            for(int j=0;j<4;j++)for(int i=0;i<4;i++){auto p=colourAt(x+cell*(i+.5f)/4,y+cell*(j+.5f)/4);sum[0]+=p&255;sum[1]+=p>>8&255;sum[2]+=p>>16;}
            c.box({x,y,min(cell,b.x+b.w-x),min(cell,b.y+b.h-y)},0,sum[2]/16<<16|sum[1]/16<<8|sum[0]/16);
        }
    }
    Box bar()const{
        float w=int(Buttons)*46.f+10,x=clamp(area.x+area.w/2-w/2,8.f,max(8.f,shot->w-w-8)),y=area.y+area.h+12;
        if(y+52>shot->h-8)y=max(8.f,area.y-64);
        if(area.y<72&&area.y+area.h+72>shot->h)y=area.y+area.h-68; // the whole screen is chosen
        return {x,y,w,52};
    }
    int button(float x,float y)const{
        Box b=bar();return area.w>0&&!drawing&&b.has(x,y)?clamp(int((x-b.x-5)/46),0,Buttons-1):-1;
    }
    void draw(Canvas& c)override{
        if(!image)image=bitmap(c,*shot);
        if(image)c.rt->DrawBitmap(image,D2D1::RectF(shot->x,shot->y,shot->x+shot->w,shot->y+shot->h));
        const float w=shot->w,h=shot->h;
        if(picking){
            unsigned tone=colourAt(pos.x,pos.y);const float cell=13;
            Box b{pos.x+22+186>w?pos.x-208:pos.x+22,pos.y+22+214>h?pos.y-236:pos.y+22,186,214};
            c.shadow(b,20,.4f);c.box(b,20,0x17181f);
            c.clipped({b.x+7,b.y+7,172,160},14,[&]{
                for(int j=-6;j<=6;j++)for(int i=-6;i<=6;i++)c.box({b.x+93+(i-.5f)*cell,b.y+87+(j-.5f)*cell,cell+.5f,cell+.5f},0,colourAt(pos.x+i,pos.y+j));
            });
            c.box({b.x+93-cell/2-1,b.y+87-cell/2-1,cell+2,cell+2},2,0,1,3);c.box({b.x+93-cell/2-1,b.y+87-cell/2-1,cell+2,cell+2},2,white,1,1.5f);
            c.box({b.x+14,b.y+177,26,26},8,tone);c.box({b.x+14,b.y+177,26,26},8,white,.35f,1);
            c.text(name(tone),{b.x+50,b.y+175,126,30},17,white,600);return;
        }
        if(area.w<=0){
            c.box({0,0,w,h},0,0,.38f);Box b{w/2-250,h/2-34,500,68};c.box(b,22,0x17181f,.9f);
            c.text(ru(L"Выделите часть экрана"),{b.x,b.y+9,b.w,28},17,white,600,1);
            c.text(ru(L"Enter: весь экран     Esc: выйти"),{b.x,b.y+35,b.w,22},13,white,450,1,.75f);return;
        }
        c.box({0,0,w,area.y},0,0,.42f);c.box({0,area.y+area.h,w,h-area.y-area.h},0,0,.42f);
        c.box({0,area.y,area.x,area.h},0,0,.42f);c.box({area.x+area.w,area.y,w-area.x-area.w,area.h},0,0,.42f);
        c.rt->PushAxisAlignedClip(area.rect(),D2D1_ANTIALIAS_MODE_ALIASED);
        for(auto& m:marks)mark(c,m);
        if(drawing&&tool!=Choose)mark(c,{tool,from.x,from.y,pos.x,pos.y});
        c.rt->PopAxisAlignedClip();
        c.box({area.x-1,area.y-1,area.w+2,area.h+2},0,white,1,1.5f);
        if(drawing)return;
        Box b=bar();c.shadow(b,26,.35f);c.box(b,26,0x1b1c24,.96f);c.box(b,26,white,.2f,1);
        const wchar_t glyphs[]={0xef20,0,0xf5ed,0xe7a7,0xe8d2,0xe8c8,0xe74e,0xe711};
        const wchar_t* names[]={ru(L"Другая часть"),ru(L"Стрелка"),ru(L"Спрятать"),ru(L"Отменить"),ru(L"Взять текст"),ru(L"Копировать"),ru(L"Сохранить"),ru(L"Закрыть")};
        for(int i=0;i<Buttons;i++){
            Box at{b.x+5+i*46,b.y+3,46,46};bool on=(i==Arrow||i==Hide)&&tool==i;
            if(on)c.dot(at.x+23,at.y+23,20,accentColor());else if(hot==i)c.dot(at.x+23,at.y+23,20,white,.16f);
            if(i==Arrow){c.line(at.x+15,at.y+31,at.x+31,at.y+15,2,white);c.line(at.x+31,at.y+15,at.x+21,at.y+15,2,white);c.line(at.x+31,at.y+15,at.x+31,at.y+25,2,white);}
            else c.sym(glyphs[i],at,17,white,i==Undo&&marks.empty()?.35f:1);
        }
        if(hot>=0){
            float tw=Canvas::textWidth(names[hot],12.5f,600)+20,x=b.x+28+hot*46-tw/2;bool below=b.y+84<h;
            c.box({x,below?b.y+58:b.y-30,tw,24},8,0x1b1c24,.96f);c.text(names[hot],{x,below?b.y+58:b.y-30,tw,24},12.5f,white,600,1);
        }
    }
    static wstring name(unsigned tone){wchar_t s[8];swprintf(s,8,L"#%06X",tone);return s;}
    void event(UINT msg,WPARAM a,float x,float y)override{
        MSG next;
        if(msg==WM_MOUSEMOVE){
            pos={x,y};int now=picking?-1:button(x,y);
            if(!picking&&!drawing&&now==hot)return;
            hot=now;
            if(!PeekMessageW(&next,w,WM_MOUSEMOVE,WM_MOUSEMOVE,PM_NOREMOVE))paint(); // only the last place matters
            return;
        }
        if(msg==WM_KEYDOWN){
            if(a==VK_ESCAPE)finish(0);
            else if(a==VK_RETURN){if(picking)finish(Copy);else if(area.w<=0){area={float(shot->x),float(shot->y),float(shot->w),float(shot->h)};paint();}else finish(Copy);}
            else if(!picking&&a=='Z'&&GetKeyState(VK_CONTROL)<0&&!marks.empty()){marks.pop_back();paint();}
            else if(!picking&&area.w>0&&GetKeyState(VK_CONTROL)<0&&(a=='C'||a=='S'))finish(a=='C'?Copy:Save);
            return;
        }
        if(msg==WM_RBUTTONUP){finish(0);return;}
        if(msg==WM_LBUTTONDOWN){
            pos={x,y};if(picking){finish(Copy);return;}
            int id=button(x,y);
            if(id==Choose){area={};marks.clear();tool=Choose;}
            else if(id==Arrow||id==Hide)tool=tool==id?int(Choose):id;
            else if(id==Undo){if(!marks.empty())marks.pop_back();}
            else if(id==Quit){finish(0);return;}
            else if(id>=0){finish(id);return;}
            else if(area.w<=0||tool!=Choose){drawing=true;from=pos;}
            hot=-1;paint();return;
        }
        if(msg==WM_LBUTTONUP&&drawing){
            drawing=false;pos={x,y};Box b=span(from,pos);
            if(tool==Choose){
                // Whole pixels, so that the saved picture is not blurred.
                float r=min<float>(b.x+b.w,shot->x+shot->w),d=min<float>(b.y+b.h,shot->y+shot->h);b.x=floorf(max(b.x,float(shot->x)));b.y=floorf(max(b.y,float(shot->y)));b.w=floorf(r-b.x);b.h=floorf(d-b.y);
                if(b.w>=8&&b.h>=8)area=b;
            }else if(max(b.w,b.h)>=6)marks.push_back({tool,from.x,from.y,pos.x,pos.y});
            paint();
        }
    }
    unique_ptr<Canvas> compose()const{
        if(area.w<1||area.h<1)return nullptr;
        auto out=make_unique<Canvas>(int(area.w),int(area.h));auto& c=*out;c.begin();
        auto all=bitmap(c,*shot);if(!all)return nullptr;
        {Transform tr(c,at(-area.x,-area.y));
            c.rt->DrawBitmap(all,D2D1::RectF(shot->x,shot->y,shot->x+shot->w,shot->y+shot->h),1,D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
            for(auto& m:marks)mark(c,m);}
        drop(all);if(!c.end())return nullptr;
        GdiFlush();for(size_t i=0,n=size_t(out->width)*out->height;i<n;i++)static_cast<DWORD*>(out->pixels)[i]|=0xff000000;
        return out;
    }
};
static bool copyPicture(HWND owner,const Canvas& c){
    const size_t line=size_t(c.width)*4;HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,sizeof(BITMAPINFOHEADER)+line*c.height);
    if(!h)return false;
    auto p=static_cast<BYTE*>(GlobalLock(h));*reinterpret_cast<BITMAPINFOHEADER*>(p)={sizeof(BITMAPINFOHEADER),c.width,c.height,1,32,BI_RGB,DWORD(line*c.height)};
    p+=sizeof(BITMAPINFOHEADER);for(int y=0;y<c.height;y++)memcpy(p+line*y,static_cast<const BYTE*>(c.pixels)+line*(c.height-1-y),line);
    GlobalUnlock(h);
    if(!OpenClipboard(owner)){GlobalFree(h);return false;}
    EmptyClipboard();bool ok=SetClipboardData(CF_DIB,h)!=nullptr;if(!ok)GlobalFree(h);
    CloseClipboard();return ok;
}
// "Снимок 2026-12-28 04-50-12.png" in a folder of the user, made when it is missing.
static wstring freshFile(const KNOWNFOLDERID& folder,const wchar_t* name,const wchar_t* ending){
    PWSTR p=nullptr;wstring dir;if(SUCCEEDED(SHGetKnownFolderPath(folder,KF_FLAG_CREATE,nullptr,&p)))dir=p;
    CoTaskMemFree(p);if(dir.empty())return L"";
    SYSTEMTIME t;GetLocalTime(&t);wchar_t s[64];swprintf(s,64,L" %04d-%02d-%02d %02d-%02d-%02d",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    return dir+L"\\"+name+s+ending;
}