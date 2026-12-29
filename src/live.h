#pragma once
#include "record.h"
#include "wallpaper.h"
#include "card.h"
#include <d3d11.h>
#include <d3d10.h>
// The user's own wallpapers: pictures, animated GIF and video. They are copied into one folder next to
// the settings, so the originals may be moved or deleted. A video also gets a still picture beside it.
namespace walls {
struct Item {wstring name;bool moving=false;};
static vector<Item> list;
constexpr size_t most=200;
constexpr ULONGLONG largest=500ull<<20;
static wstring folder(){return Canvas::wallFolder();}
static wstring path(const wstring& name){return folder()+L"\\"+name;}
static wstring ending(const wstring& name){
    auto dot=name.rfind(L'.');wstring s=dot==wstring::npos?L"":name.substr(dot+1);CharLowerBuffW(s.data(),DWORD(s.size()));return s;
}
static bool video(const wstring& name){
    static const wchar_t* kinds[]={L"mp4",L"m4v",L"mov",L"wmv",L"avi",L"mkv",L"webm"};auto s=ending(name);
    return any_of(begin(kinds),end(kinds),[&](auto k){return s==k;});
}
static bool manyFrames(const wstring& file){
    IWICBitmapDecoder* d=nullptr;UINT n=0;
    if(SUCCEEDED(wic->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d)))d->GetFrameCount(&n);
    drop(d);return n>1;
}
static bool moves(const wstring& name){return video(name)||(ending(name)==L"gif"&&manyFrames(path(name)));}
static void refresh(){
    list.clear();WIN32_FIND_DATAW f{};HANDLE h=FindFirstFileW((folder()+L"\\img-*").c_str(),&f);
    if(h==INVALID_HANDLE_VALUE)return;
    do{
        wstring name=f.cFileName;
        // A second dot: the still picture of a video.
        if(!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&count(name.begin(),name.end(),L'.')<2&&list.size()<most)list.push_back({name,moves(name)});
    }while(FindNextFileW(h,&f));
    FindClose(h);
    sort(list.begin(),list.end(),[](auto& a,auto& b){return a.name>b.name;}); // the newest first
}
// Reads the frames of a video, already scaled to cover the screen.
struct Film {
    recorder::Media mf;bool started=false;
    IMFSourceReader* reader=nullptr;
    IMFDXGIDeviceManager* gpu=nullptr;bool asked=false;
    // The video card decodes and scales. Without one that can, the processor does it.
    void findGpu(){
        if(exchange(asked,true))return;
        static const HMODULE lib=LoadLibraryExW(L"d3d11.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto make=recorder::Media::find<decltype(&D3D11CreateDevice)>(lib,"D3D11CreateDevice");
        auto manager=recorder::Media::find<decltype(&MFCreateDXGIDeviceManager)>(mf.plat,"MFCreateDXGIDeviceManager");
        ID3D11Device* device=nullptr;ID3D10Multithread* many=nullptr;UINT token=0;
        if(make&&manager&&SUCCEEDED(make(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_VIDEO_SUPPORT|D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,nullptr))&&
           SUCCEEDED(device->QueryInterface(__uuidof(ID3D10Multithread),reinterpret_cast<void**>(&many)))){
            many->SetMultithreadProtected(TRUE);
            if(FAILED(manager(&token,&gpu))||FAILED(gpu->ResetDevice(device,token)))drop(gpu);
        }
        drop(many);drop(device);
    }
    int w=0,h=0,stride=0;
    ~Film(){close();if(started)mf.shut();}
    void close(){drop(reader);drop(gpu);asked=false;}
    void forget(){drop(reader);}
    bool open(const wstring& file,int sw,int sh){
        close();
        if(!mf.ok()||!mf.reader||!mf.attributes)return false;
        if(!started&&!(started=SUCCEEDED(mf.start(MF_VERSION,MFSTARTUP_LITE))))return false;
        constexpr DWORD first=DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM),all=DWORD(MF_SOURCE_READER_ALL_STREAMS);
        // The newer converter also scales. The older one only changes the colours.
        findGpu();
        for(int way=gpu?0:1;way<3;way++){
            const GUID* converter=way<2?&MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING:&MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING;
            IMFAttributes* a=nullptr;IMFMediaType* from=nullptr;IMFMediaType* to=nullptr;UINT64 size=0;
            bool ok=SUCCEEDED(mf.attributes(&a,2))&&SUCCEEDED(a->SetUINT32(*converter,TRUE))&&(way||SUCCEEDED(a->SetUnknown(MF_SOURCE_READER_D3D_MANAGER,gpu)))&&SUCCEEDED(mf.reader(file.c_str(),a,&reader))&&
                SUCCEEDED(reader->SetStreamSelection(all,FALSE))&&SUCCEEDED(reader->SetStreamSelection(first,TRUE))&&
                SUCCEEDED(reader->GetNativeMediaType(first,0,&from))&&SUCCEEDED(from->GetUINT64(MF_MT_FRAME_SIZE,&size));
            const int nw=int(size>>32),nh=int(size&0xffffffff);
            ok=ok&&nw>0&&nh>0&&nw<=8192&&nh<=8192&&SUCCEEDED(mf.type(&to))&&SUCCEEDED(to->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video))&&
                SUCCEEDED(to->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32));
            if(ok&&way<2){
                double k=max(double(sw)/nw,double(sh)/nh);UINT64 tw=UINT64(ceil(nw*k/2))*2,th=UINT64(ceil(nh*k/2))*2;
                to->SetUINT64(MF_MT_FRAME_SIZE,tw<<32|th);
            }
            ok=ok&&SUCCEEDED(reader->SetCurrentMediaType(first,nullptr,to))&&measure();
            drop(to);drop(from);drop(a);
            // A card may promise and then fail at the first frame, so one is tried.
            LONGLONG t=0;if(ok&&next(t,[](const BYTE*,int){})==Frame){seek(0);return true;}
            forget();
        }
        return false;
    }
    bool measure(){
        IMFMediaType* now=nullptr;UINT64 size=0;UINT32 step=0;
        bool ok=SUCCEEDED(reader->GetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM),&now))&&SUCCEEDED(now->GetUINT64(MF_MT_FRAME_SIZE,&size));
        if(ok){
            w=int(size>>32);h=int(size&0xffffffff);
            stride=SUCCEEDED(now->GetUINT32(MF_MT_DEFAULT_STRIDE,&step))?int(INT32(step)):w*4;
        }
        drop(now);return ok&&w>0&&h>0&&abs(stride)>=w*4;
    }
    void seek(LONGLONG at){PROPVARIANT v{};v.vt=VT_I8;v.hVal.QuadPart=at;reader->SetCurrentPosition(GUID_NULL,v);}
    enum Result {Failed,Ended,Frame};
    // use(first row, bytes to the next row) is called while the frame is locked.
    template<class F>Result next(LONGLONG& time,F use){
        for(int tries=0;tries<200;tries++){
            DWORD flags=0;IMFSample* sample=nullptr;IMFMediaBuffer* buffer=nullptr;BYTE* data=nullptr;DWORD size=0;
            if(FAILED(reader->ReadSample(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM),0,nullptr,&flags,&time,&sample))||(flags&MF_SOURCE_READERF_ERROR)){drop(sample);return Failed;}
            if((flags&MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)&&!measure()){drop(sample);return Failed;}
            if(flags&MF_SOURCE_READERF_ENDOFSTREAM){drop(sample);return Ended;}
            if(!sample)continue;
            bool ok=SUCCEEDED(sample->ConvertToContiguousBuffer(&buffer))&&SUCCEEDED(buffer->Lock(&data,nullptr,&size));
            if(ok){
                const size_t row=size_t(abs(stride));
                if(size>=row*(h-1)+size_t(w)*4)use(stride<0?data+row*(h-1):data,stride);
                buffer->Unlock();
            }
            drop(buffer);drop(sample);return ok?Frame:Failed;
        }
        return Failed;
    }
};
// The middle of a frame that covers the place, without alpha.
static void cover(uint32_t* to,int w,int h,const BYTE* from,int fw,int fh,int stride){
    const int dx=max(0,(fw-w)/2),dy=max(0,(fh-h)/2),cols=min(w,fw),rows=min(h,fh);
    for(int y=0;y<rows;y++){
        auto a=reinterpret_cast<const uint32_t*>(from+ptrdiff_t(y+dy)*stride)+dx;auto b=to+size_t(y)*w;
        for(int x=0;x<cols;x++)b[x]=a[x]|0xff000000;
    }
}
static bool poster(const wstring& file,const wstring& out){
    Film film;if(!film.open(file,1920,1080))return false;
    // Many videos begin with a black frame, so the picture is taken a second later.
    unique_ptr<Canvas> c;LONGLONG t=0;
    auto take=[&](const BYTE* px,int stride){
        c=make_unique<Canvas>(1920,1080);auto p=static_cast<uint32_t*>(c->pixels);
        fill(p,p+1920*1080,0xff000000);
        if(film.w>=1920&&film.h>=1080)cover(p,1920,1080,px,film.w,film.h,stride);
        else{
            auto pic=make_unique<Canvas>(film.w,film.h);cover(static_cast<uint32_t*>(pic->pixels),film.w,film.h,px,film.w,film.h,stride);GdiFlush();
            double k=min(film.w/1920.,film.h/1080.);int w=int(1920*k),h=int(1080*k);SetStretchBltMode(c->dc,HALFTONE);
            StretchBlt(c->dc,0,0,1920,1080,pic->dc,(film.w-w)/2,(film.h-h)/2,w,h,SRCCOPY);GdiFlush();for(int i=0;i<1920*1080;i++)p[i]|=0xff000000;
        }
    };
    film.seek(10000000);
    if(film.next(t,take)!=Film::Frame||!c){film.seek(0);if(film.next(t,take)!=Film::Frame||!c)return false;}
    return c->save(out.c_str());
}
static void remove(const wstring& name);
// Copies a file into the gallery. Returns its new name, or nothing and the reason.
static wstring add(const wstring& file,const wchar_t*& why){
    WIN32_FILE_ATTRIBUTE_DATA a{};why=ru(L"Не удалось открыть этот файл. Подойдут картинки, GIF и видео.");
    if(!GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&a)||(a.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))return L"";
    if((ULONGLONG(a.nFileSizeHigh)<<32|a.nFileSizeLow)>largest){why=ru(L"Файл больше 500 МБ. Выберите поменьше.");return L"";}
    if(list.size()>=most){why=ru(L"В галерее уже 200 обоев. Сначала уберите лишние.");return L"";}
    const bool film=video(file);if(!film&&!Canvas::readable(file))return L"";
    CreateDirectoryW(folder().c_str(),nullptr);
    // The settings file knows only Latin letters, so the copy gets a plain name. It grows with time.
    SYSTEMTIME now;GetSystemTime(&now);FILETIME stamp;SystemTimeToFileTime(&now,&stamp);
    static unsigned count=0;wchar_t name[64];auto end=ending(file);if(end.size()>5||end.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789")!=wstring::npos)end=L"img";
    do swprintf(name,64,L"img-%08x%08x%03u.%ls",unsigned(stamp.dwHighDateTime),unsigned(stamp.dwLowDateTime),count++%1000,end.c_str());while(exists(path(name)));
    if(!CopyFileW(file.c_str(),path(name).c_str(),TRUE)){why=ru(L"Не удалось скопировать файл. Проверьте место на диске.");return L"";}
    SetFileAttributesW(path(name).c_str(),FILE_ATTRIBUTE_NORMAL);
    if(film&&!poster(path(name),path(name)+L".png")){remove(name);why=ru(L"Windows не смогла прочитать это видео. Попробуйте MP4.");return L"";}
    return name;
}
static void remove(const wstring& name){
    if(name.empty()||name.find_first_of(L"\\/:")!=wstring::npos)return;
    DeleteFileW(path(name).c_str());DeleteFileW((path(name)+L".png").c_str());
}
// Draws a moving wallpaper into the picture of the desktop, on a thread of its own. Without sound.
struct Player {
    wstring name;
    shared_ptr<wallpaper::State> to;
    atomic<bool> stop=false,paused=false;
    atomic<int> frames=0;
    atomic<bool> failed=false,byCard=false; // byCard: the video card does the work
    thread worker;
    HANDLE alarm=nullptr;         // Sleep alone is late by up to 16 ms, and the film would stumble
    ~Player(){halt();}
    void halt(){stop=true;if(worker.joinable())worker.join();name.clear();to.reset();}
    void start(const wstring& file,shared_ptr<wallpaper::State> target){
        halt();name=file;to=move(target);stop=false;failed=byCard=false;frames=0;
        if(!alarm)alarm=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
        try{worker=thread([this]{
            CoInitializeEx(nullptr,COINIT_MULTITHREADED);SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
            failed=!(video(name)?cardFilm()||film():gif());plain();CoUninitialize();
        });}catch(const system_error&){failed=true;}
    }
    // False when it is time to end.
    bool wait(double until){
        while(!stop){
            double left=until-motion::now();if(left<=0)return true;
            LARGE_INTEGER due{};due.QuadPart=-LONGLONG(min(left,40.)*10000);
            if(alarm&&SetWaitableTimer(alarm,&due,0,nullptr,nullptr,FALSE))WaitForSingleObject(alarm,60);else Sleep(DWORD(clamp(left,1.,40.)));
        }
        return false;
    }
    template<class F>void show(F draw){
        {
            lock_guard guard(to->lock);if(!to->image)return;
            draw(*to->image);GdiFlush();
        }
        InvalidateRect(to->window,nullptr,FALSE);frames++;
    }
    // Ordinary painting takes the window back, with the last picture kept for the glass.
    void plain(){byCard=false;if(to&&to->film.exchange(false))InvalidateRect(to->window,nullptr,FALSE);}
    void shown(Card& c){
        byCard=true;to->film=true;frames++;
        c.fetch([&](const BYTE* px,int stride){
            lock_guard guard(to->lock);if(to->image){GdiFlush();cover(static_cast<uint32_t*>(to->image->pixels),to->w,to->h,px,to->w,to->h,stride);}
        });
    }
    // False: the card or the driver cannot, then the older way below does it.
    bool cardFilm(){
        Card c;const auto file=path(name);if(!c.open(to->window,to->w,to->h)||!c.load(file))return false;
        double begin=motion::now(),last=-1000;LONGLONG t=0;int empty=0;
        while(!stop){
            if(paused){
                // After a while everything is let go: a game gets its memory back.
                const double since=motion::now();const LONGLONG at=t;
                while(paused&&!stop){Sleep(60);if(c.dev&&motion::now()-since>5000){plain();c.close();}}
                if(stop)break;
                if(!c.dev){if(!c.open(to->window,to->w,to->h)||!c.load(file))return false;c.seek(at);}
                begin+=motion::now()-since;
            }
            IMFSample* sample=nullptr;LONGLONG now=0;auto result=c.next(now,sample);
            if(result==Card::Failed)return false;
            if(result==Card::Ended){
                if(++empty>2)return false;
                c.seek(0);begin=motion::now()+5;last=-1000;t=0;continue;
            }
            const double at=now/10000.;t=now;
            // Sixty pictures a second are enough.
            if(at<last||at-last>=15){
                if(motion::now()-begin-at>120)begin=motion::now()-at; // too slow: go on from here instead of running after it
                bool ok=true;if(wait(begin+at-4)){ok=c.show(sample);if(ok){shown(c);last=at;empty=0;}} // the rest of the time the card waits for the screen
                if(!ok){drop(sample);return false;}
            }
            drop(sample);
        }
        return true;
    }
    bool film(){
        Film f;const auto file=path(name);if(!f.open(file,to->w,to->h))return false;
        double begin=motion::now(),shown=-1000;LONGLONG t=0;int empty=0;
        while(!stop){
            if(paused){
                // After a while the decoder is let go: a game gets its memory back.
                const double since=motion::now();const LONGLONG at=t;
                while(paused&&!stop){Sleep(60);if(f.reader&&motion::now()-since>5000)f.close();}
                if(stop)break;
                if(!f.reader){if(!f.open(file,to->w,to->h))return false;f.seek(at);}
                begin+=motion::now()-since;
            }
            LONGLONG now=0;bool drawn=false;
            auto result=f.next(now,[&](const BYTE* px,int stride){
                const double due=begin+now/10000.;
                if(now/10000.-shown<30&&now/10000.>=shown)return; // thirty pictures a second are enough
                if(motion::now()-due>120)begin=motion::now()-now/10000.; // too slow: go on from here instead of running after it
                if(!wait(begin+now/10000.))return;
                show([&](Canvas& c){
                    if(f.w>=to->w&&f.h>=to->h)cover(static_cast<uint32_t*>(c.pixels),to->w,to->h,px,f.w,f.h,stride);
                    else{
                        BITMAPINFO bm{};bm.bmiHeader={sizeof(BITMAPINFOHEADER),f.w,stride<0?f.h:-f.h,1,32,BI_RGB};
                        double k=min(double(f.w)/to->w,double(f.h)/to->h);int w=int(to->w*k),h=int(to->h*k);
                        SetStretchBltMode(c.dc,COLORONCOLOR);
                        StretchDIBits(c.dc,0,0,to->w,to->h,(f.w-w)/2,(f.h-h)/2,w,h,stride<0?px-size_t(-stride)*(f.h-1):px,&bm,DIB_RGB_COLORS,SRCCOPY);
                    }
                });
                shown=now/10000.;drawn=true;
            });
            if(result==Film::Failed)return false;
            if(result==Film::Ended){
                if(++empty>2)return false; // nothing but the end: not a video we can show
                f.seek(0);begin=motion::now()+15;shown=-1000;t=0;continue;
            }
            if(drawn)empty=0;
            t=now;
        }
        return true;
    }
    static UINT number(IWICMetadataQueryReader* m,const wchar_t* key){
        PROPVARIANT v{};UINT n=0;if(m&&SUCCEEDED(m->GetMetadataByName(key,&v)))n=v.vt==VT_UI1?v.bVal:v.vt==VT_UI2?v.uiVal:0;
        PropVariantClear(&v);return n;
    }
    // A GIF stores only what changes, so the pictures are put together one over another.
    bool gif(){
        IWICImagingFactory* own=nullptr;IWICBitmapDecoder* d=nullptr;IWICMetadataQueryReader* meta=nullptr;UINT n=0;bool ok=false;
        if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&own)))&&
           SUCCEEDED(own->CreateDecoderFromFilename(path(name).c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d))&&SUCCEEDED(d->GetFrameCount(&n))&&n>1){
            d->GetMetadataQueryReader(&meta);
            const int w=int(number(meta,L"/logscrdesc/Width")),h=int(number(meta,L"/logscrdesc/Height"));
            if(w>0&&h>0&&w<=4096&&h<=4096){
                ok=true;vector<uint32_t> all(size_t(w)*h),kept,part;double due=motion::now();
                Card card;bool fast=card.open(to->window,to->w,to->h);
                for(UINT i=0;!stop&&ok;i=(i+1)%n){
                    while(paused&&!stop){Sleep(60);due=motion::now();}
                    if(!i)fill(all.begin(),all.end(),0xff000000);
                    IWICBitmapFrameDecode* frame=nullptr;IWICFormatConverter* conv=nullptr;IWICMetadataQueryReader* m=nullptr;UINT fw=0,fh=0;
                    ok=SUCCEEDED(d->GetFrame(i,&frame))&&SUCCEEDED(frame->GetSize(&fw,&fh))&&fw<=4096&&fh<=4096&&SUCCEEDED(own->CreateFormatConverter(&conv))&&
                        SUCCEEDED(conv->Initialize(frame,GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
                    if(ok){
                        part.resize(size_t(fw)*fh);ok=SUCCEEDED(conv->CopyPixels(nullptr,fw*4,UINT(part.size()*4),reinterpret_cast<BYTE*>(part.data())));
                        frame->GetMetadataQueryReader(&m);
                    }
                    if(ok){
                        const int left=int(number(m,L"/imgdesc/Left")),top=int(number(m,L"/imgdesc/Top")),after=int(number(m,L"/grctlext/Disposal"));
                        const UINT delay=number(m,L"/grctlext/Delay");
                        if(after==3)kept=all;
                        for(int y=0;y<int(fh)&&y+top<h;y++)for(int x=0;x<int(fw)&&x+left<w;x++)if(uint32_t p=part[size_t(y)*fw+x];p>>24)all[size_t(y+top)*w+x+left]=p|0xff000000;
                        if(wait(due)){
                            if(fast&&(fast=card.put(all.data(),w,h)))shown(card);
                            else plain(),show([&](Canvas& c){
                                BITMAPINFO bm{};bm.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
                                double k=min(double(w)/to->w,double(h)/to->h);int cw=max(1,int(to->w*k)),ch=max(1,int(to->h*k));
                                SetStretchBltMode(c.dc,HALFTONE);StretchDIBits(c.dc,0,0,to->w,to->h,(w-cw)/2,(h-ch)/2,cw,ch,all.data(),&bm,DIB_RGB_COLORS,SRCCOPY);
                                GdiFlush();auto px=static_cast<uint32_t*>(c.pixels);for(size_t j=size_t(to->w)*to->h;j--;)px[j]|=0xff000000;
                            });
                            due=max(due,motion::now()-50)+max(delay<2?100u:delay*10,33u);
                        }
                        if(after==2)for(int y=0;y<int(fh)&&y+top<h;y++)for(int x=0;x<int(fw)&&x+left<w;x++)all[size_t(y+top)*w+x+left]=0xff000000;
                        if(after==3)all=kept;
                    }
                    drop(m);drop(conv);drop(frame);
                }
            }
        }
        drop(meta);drop(d);drop(own);return ok;
    }
};
static Player player;
}
