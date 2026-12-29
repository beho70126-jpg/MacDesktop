#pragma once
#include <shobjidl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atomic>
#include <mutex>
#include <thread>
// Icons and picture previews from the Windows shell, read on one background thread.
struct Picture {
    int w=0,h=0; // zero: Windows has no preview for the file
    vector<BYTE> px;
    unsigned used=0;
};
struct Thumbs {
    static constexpr size_t most=96<<20;
    struct State {
        mutex guard;
        vector<pair<wstring,int>> queue;
        pair<wstring,int> busy; // being read now: asking again must not load and count it twice
        map<wstring,shared_ptr<Picture>> ready;
        bool running=false;
        unsigned clock=0;
        size_t bytes=0;
        HWND notify=nullptr;
        UINT message=0;
    };
    shared_ptr<State> s=make_shared<State>();
    static wstring key(const wstring& path,int size){return to_wstring(size)+L"|"+path;}
    static shared_ptr<Picture> load(const wstring& path,int size){
        auto out=make_shared<Picture>();
        IShellItemImageFactory* item=nullptr;HBITMAP bmp=nullptr;
        if(SUCCEEDED(SHCreateItemFromParsingName(path.c_str(),nullptr,IID_PPV_ARGS(&item)))&&
           SUCCEEDED(item->GetImage({size,size},SIIGBF_RESIZETOFIT,&bmp))){
            BITMAP info{};GetObjectW(bmp,sizeof(info),&info);
            int w=info.bmWidth,h=abs(info.bmHeight);
            if(w>0&&h>0&&w<=4096&&h<=4096){
                BITMAPINFO bm{};bm.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
                out->px.resize(size_t(w)*h*4);
                HDC dc=GetDC(nullptr);
                if(GetDIBits(dc,bmp,0,h,out->px.data(),&bm,DIB_RGB_COLORS)==h){out->w=w;out->h=h;}
                ReleaseDC(nullptr,dc);
                bool clear=true;
                for(size_t i=3;i<out->px.size()&&clear;i+=4)clear=!out->px[i];
                if(clear)for(size_t i=3;i<out->px.size();i+=4)out->px[i]=255;
                // Some icons come with straight alpha: a colour brighter than its own alpha gives
                // them away. Direct2D needs it premultiplied, or the edges look jagged.
                bool straight=false;
                for(size_t i=0;i<out->px.size()&&!straight;i++)straight=out->px[i]>out->px[i|3];
                if(straight)for(size_t i=0;i<out->px.size();i++)if((i&3)!=3)out->px[i]=BYTE(out->px[i]*out->px[i|3]/255);
            }
        }
        if(bmp)DeleteObject(bmp);
        drop(item);return out;
    }
    static void worker(shared_ptr<State> s){
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        for(;;){
            pair<wstring,int> job;
            {
                lock_guard lock(s->guard);
                if(s->queue.empty()){s->running=false;break;}
                job=s->busy=move(s->queue.back());s->queue.pop_back(); // newest first: what is on screen now
            }
            auto picture=load(job.first,job.second);
            lock_guard lock(s->guard);
            picture->used=++s->clock;s->busy={};
            s->ready[key(job.first,job.second)]=picture;s->bytes+=picture->px.size();
            while(s->bytes>most&&s->ready.size()>1){
                auto old=min_element(s->ready.begin(),s->ready.end(),[](auto& a,auto& b){return a.second->used<b.second->used;});
                s->bytes-=old->second->px.size();s->ready.erase(old);
            }
            if(s->notify)PostMessageW(s->notify,s->message,0,0);
        }
        CoUninitialize();
    }
    // Null while loading. A later message asks the window to draw again.
    shared_ptr<Picture> get(const wstring& path,int size){
        lock_guard lock(s->guard);
        if(auto it=s->ready.find(key(path,size));it!=s->ready.end()){it->second->used=++s->clock;return it->second;}
        if(!s->notify)return nullptr;
        pair job{path,size};
        if(job==s->busy||find(s->queue.begin(),s->queue.end(),job)!=s->queue.end())return nullptr;
        if(s->queue.size()>90)s->queue.erase(s->queue.begin());
        s->queue.push_back(move(job));
        if(!s->running){
            s->running=true;
            try{thread(worker,s).detach();}catch(const system_error&){s->running=false;}
        }
        return nullptr;
    }
    void clear(){lock_guard lock(s->guard);s->queue.clear();s->ready.clear();s->bytes=0;}
};
static void drawPicture(Canvas& c,const Picture& p,Box b,bool cover){
    if(!p.w)return;
    ID2D1Bitmap* image=nullptr;
    auto format=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
    if(FAILED(c.rt->CreateBitmap(D2D1::SizeU(p.w,p.h),p.px.data(),p.w*4,format,&image)))return;
    float fx=b.w/p.w,fy=b.h/p.h,k=cover?max(fx,fy):min(fx,fy);
    if(cover){
        float w=b.w/k,h=b.h/k,x=(p.w-w)/2,y=(p.h-h)/2;
        c.rt->DrawBitmap(image,b.rect(),1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1::RectF(x,y,x+w,y+h));
    }else{
        float w=p.w*k,h=p.h*k;
        c.rt->DrawBitmap(image,Box{b.x+(b.w-w)/2,b.y+(b.h-h)/2,w,h}.rect());
    }
    drop(image);
}
