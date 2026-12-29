#include "common.h"
#include "transport.h"
#include <roapi.h>
#include <winstring.h>
#include <asyncinfo.h>
#include <windows.devices.geolocation.h>
#include <shcore.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <thread>
#include <atomic>
#include <mutex>
#include <deque>
using Microsoft::WRL::ComPtr;

namespace transport {
// Minimal vtable declarations in Windows SDK windows.media.control.h order.
// The MinGW headers do not yet project GlobalSystemMediaTransportControlsSession.
#define GET(name,T) virtual HRESULT STDMETHODCALLTYPE name(T*)=0
template<class T> struct Operation : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknown*)=0;
    GET(get_Completed,IUnknown*);
    GET(GetResults,T);
};
struct Thumbnail : IInspectable {GET(OpenReadAsync,Operation<IInspectable*>*);};
struct Metadata : IInspectable {
    GET(Title,HSTRING);GET(Subtitle,HSTRING);GET(AlbumArtist,HSTRING);GET(Artist,HSTRING);
    GET(AlbumTitle,HSTRING);GET(Number,int);GET(Genres,IInspectable*);GET(Count,int);
    GET(Type,IInspectable*);GET(Cover,Thumbnail*);
};
struct Controls : IInspectable {
    GET(Play,boolean);GET(Pause,boolean);GET(Stop,boolean);GET(Record,boolean);
    GET(Fast,boolean);GET(Rewind,boolean);GET(Next,boolean);GET(Previous,boolean);
    GET(ChannelUp,boolean);GET(ChannelDown,boolean);GET(Toggle,boolean);
    GET(Shuffle,boolean);GET(Repeat,boolean);GET(Rate,boolean);GET(Seek,boolean);
};
struct Playback : IInspectable {GET(Buttons,Controls*);GET(Status,int);};
struct Timeline : IInspectable {
    GET(Start,INT64);GET(End,INT64);GET(Min,INT64);GET(Max,INT64);
    GET(Position,INT64);GET(Updated,INT64);
};
using Result=Operation<boolean>*;
struct Session : IInspectable {
    GET(Source,HSTRING);GET(Properties,Operation<Metadata*>*);
    GET(Time,Timeline*);GET(Info,Playback*);
    GET(Play,Result);GET(Pause,Result);GET(Stop,Result);GET(Record,Result);
    GET(Fast,Result);GET(Rewind,Result);GET(Next,Result);GET(Previous,Result);
    GET(Up,Result);GET(Down,Result);GET(Toggle,Result);
    virtual HRESULT STDMETHODCALLTYPE Repeat(int,Result*)=0;
    virtual HRESULT STDMETHODCALLTYPE Rate(double,Result*)=0;
    virtual HRESULT STDMETHODCALLTYPE Shuffle(boolean,Result*)=0;
    virtual HRESULT STDMETHODCALLTYPE Seek(INT64,Result*)=0;
};
struct Manager : IInspectable {GET(Current,Session*);};
struct Factory : IInspectable {GET(Request,Operation<Manager*>*);};
#undef GET

#define SKIP(name) virtual HRESULT STDMETHODCALLTYPE name()=0
struct OcrResult : IInspectable {SKIP(Lines);SKIP(Angle);virtual HRESULT STDMETHODCALLTYPE Text(HSTRING*)=0;};
struct OcrEngine : IInspectable {virtual HRESULT STDMETHODCALLTYPE Recognize(IInspectable*,Operation<OcrResult*>**)=0;};
struct OcrFactory : IInspectable {SKIP(Limit);SKIP(Languages);SKIP(Supported);SKIP(FromLanguage);virtual HRESULT STDMETHODCALLTYPE FromUser(OcrEngine**)=0;};
struct BitmapFactory : IInspectable {SKIP(Copy);SKIP(Convert);SKIP(Convert2);virtual HRESULT STDMETHODCALLTYPE FromBuffer(IInspectable*,int,int,int,IInspectable**)=0;};
struct BufferFactory : IInspectable {SKIP(Compare);SKIP(Random);SKIP(Number);virtual HRESULT STDMETHODCALLTYPE FromBytes(UINT32,BYTE*,IInspectable**)=0;};
#undef SKIP
struct Task {int cmd;wstring source,title;double at;};
struct State {
    atomic<bool> exit=false,detail=false;
    mutex guard;
    deque<Task> commands;
    Track current;
    HWND target=nullptr;
    HANDLE wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    ~State(){if(wake)CloseHandle(wake);}
};
static shared_ptr<State> state;
template<class T> static HRESULT factoryOf(const wchar_t* name,const GUID& id,ComPtr<T>& out){
    HSTRING key=nullptr;HRESULT hr=WindowsCreateString(name,UINT32(wcslen(name)),&key);
    if(SUCCEEDED(hr))hr=RoGetActivationFactory(key,id,reinterpret_cast<void**>(out.ReleaseAndGetAddressOf()));
    WindowsDeleteString(key);return hr;
}
template<class T> bool finish(Operation<T>* op,T* result,State& state,int ms=1750);
bool words(const uint32_t* px,int w,int h,wstring& out){
    static const GUID ocr={0x5bffa85a,0x3384,0x3540,{0x99,0x40,0x69,0x91,0x20,0xd4,0x28,0xa8}},soft={0xdf0385db,0x672f,0x4a9d,{0x80,0x6e,0xc2,0x44,0x2f,0x34,0x3e,0x86}},
        crypt={0x320b7e22,0x3cb0,0x4cdf,{0x86,0x63,0x1d,0x28,0x91,0x00,0x65,0xeb}};
    if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))return false;
    bool ok=false;
    {
        // Small letters are read much better from a larger picture.
        int k=max(w,h)<900?2:1;vector<uint32_t> big(size_t(w)*k*h*k);
        for(int y=0;y<h*k;y++)for(int x=0;x<w*k;x++)big[size_t(y)*w*k+x]=px[size_t(y/k)*w+x/k]|0xff000000;
        ComPtr<OcrFactory> engines;ComPtr<BitmapFactory> bitmaps;ComPtr<BufferFactory> buffers;
        ComPtr<OcrEngine> engine;ComPtr<IInspectable> buffer,bitmap;ComPtr<Operation<OcrResult*>> op;ComPtr<OcrResult> result;State own;HSTRING text=nullptr;
        if(SUCCEEDED(factoryOf(L"Windows.Media.Ocr.OcrEngine",ocr,engines))&&SUCCEEDED(factoryOf(L"Windows.Graphics.Imaging.SoftwareBitmap",soft,bitmaps))&&
           SUCCEEDED(factoryOf(L"Windows.Security.Cryptography.CryptographicBuffer",crypt,buffers))&&SUCCEEDED(engines->FromUser(&engine))&&engine&&
           SUCCEEDED(buffers->FromBytes(UINT32(big.size()*4),reinterpret_cast<BYTE*>(big.data()),&buffer))&&
           SUCCEEDED(bitmaps->FromBuffer(buffer.Get(),87,w*k,h*k,&bitmap))&& // 87: Bgra8
           SUCCEEDED(engine->Recognize(bitmap.Get(),&op))&&finish(op.Get(),result.GetAddressOf(),own,12000)&&result&&SUCCEEDED(result->Text(&text))){
            UINT32 n=0;auto p=WindowsGetStringRawBuffer(text,&n);out.assign(p,n);WindowsDeleteString(text);ok=true;
        }
    }
    RoUninitialize();return ok;
}
template<class T> bool finish(Operation<T>* op,T* result,State& state,int ms){
    if(!op)return false;
    ComPtr<IAsyncInfo> info;
    if(FAILED(op->QueryInterface(IID_PPV_ARGS(&info))))return false;
    auto until=GetTickCount64()+ms;
    while(!state.exit&&GetTickCount64()<until){
        AsyncStatus status{};
        if(FAILED(info->get_Status(&status)))return false;
        if(status==Completed)return SUCCEEDED(op->GetResults(result));
        if(status!=Started)return false;
        Sleep(8);
    }
    info->Cancel();return false;
}
static ComPtr<Manager> manager(State& state){
    constexpr GUID id{0x2050c4ee,0x11a0,0x57de,{0xae,0xd7,0xc9,0x7c,0x70,0x33,0x82,0x45}};
    constexpr wchar_t name[]=L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
    HSTRING key=nullptr;
    ComPtr<Manager> mgr;
    ComPtr<Factory> factory;
    if(FAILED(WindowsCreateString(name,size(name)-1,&key)))return {};
    auto hr=RoGetActivationFactory(key,id,reinterpret_cast<void**>(factory.GetAddressOf()));
    WindowsDeleteString(key);
    if(FAILED(hr)||!factory)return {};
    ComPtr<Operation<Manager*>> op;
    if(SUCCEEDED(factory->Request(&op)))finish(op.Get(),mgr.GetAddressOf(),state);
    return mgr;
}
template<class T> wstring get(T* obj,HRESULT (STDMETHODCALLTYPE T::*fn)(HSTRING*)){
    HSTRING str=nullptr;
    wstring value;
    if(SUCCEEDED((obj->*fn)(&str))&&str){
        UINT32 length=0;
        auto p=WindowsGetStringRawBuffer(str,&length);
        value.assign(p,min(512u,length));
    }
    WindowsDeleteString(str);
    return value;
}
// Read only the thumbnail provided by the active Windows session. Never retain
// original streams or full-size images. The UI receives a square of 128 pixels, or of up
// to 640 for the full-screen player.
static shared_ptr<vector<BYTE>> cover(Metadata* data,State& s,bool large=false){
    ComPtr<Thumbnail> ref;ComPtr<Operation<IInspectable*>> op;
    ComPtr<IInspectable> stream;ComPtr<IStream> file;
    if(FAILED(data->Cover(&ref))||!ref||FAILED(ref->OpenReadAsync(&op))||
       !finish(op.Get(),stream.GetAddressOf(),s)||!stream||
       FAILED(CreateStreamOverRandomAccessStream(stream.Get(),IID_PPV_ARGS(&file))))return {};
    ComPtr<IWICImagingFactory> wic;
    ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapScaler> scaler;ComPtr<IWICBitmapClipper> middle;ComPtr<IWICFormatConverter> fmt;
    UINT w=0,h=0;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)))||
       FAILED(wic->CreateDecoderFromStream(file.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder))||
       FAILED(decoder->GetFrame(0,&frame))||FAILED(frame->GetSize(&w,&h))||!w||!h||w>8192||h>8192)return {};
    // The picture of a video is wide: take the middle of it.
    const UINT side=min(w,h),n=large?clamp(side,128u,640u):128;WICRect part{int(w-side)/2,int(h-side)/2,int(side),int(side)};
    if(FAILED(wic->CreateBitmapClipper(&middle))||FAILED(middle->Initialize(frame.Get(),&part))||
       FAILED(wic->CreateBitmapScaler(&scaler))||
       FAILED(scaler->Initialize(middle.Get(),n,n,large?WICBitmapInterpolationModeFant:WICBitmapInterpolationModeLinear))||
       FAILED(wic->CreateFormatConverter(&fmt))||
       FAILED(fmt->Initialize(scaler.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return {};
    auto out=make_shared<vector<BYTE>>(size_t(n)*n*4);
    if(FAILED(fmt->CopyPixels(nullptr,n*4,out->size(),out->data())))return {};
    return out;
}
// Asks the Windows location service, which obeys the user's privacy settings. The older
// ILocation interface finds nothing on some PCs where this one does.
bool position(double& latitude,double& longitude){
    using namespace ABI::Windows::Devices::Geolocation;
    if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))return false;
    bool ok=false;
    {
        constexpr wchar_t name[]=L"Windows.Devices.Geolocation.Geolocator";
        HSTRING key=nullptr;State wait;
        ComPtr<IInspectable> object;ComPtr<IGeolocator> source;
        ComPtr<IUnknown> raw;ComPtr<IGeoposition> spot;ComPtr<IGeocoordinate> point;
        if(SUCCEEDED(WindowsCreateString(name,size(name)-1,&key))&&SUCCEEDED(RoActivateInstance(key,&object))&&
           SUCCEEDED(object.As(&source))&&
           SUCCEEDED(source->GetGeopositionAsync(reinterpret_cast<ABI::Windows::Foundation::IAsyncOperation<Geoposition*>**>(raw.GetAddressOf())))){
            auto op=reinterpret_cast<Operation<IInspectable*>*>(raw.Get());
            ComPtr<IInspectable> result;
            ok=finish(op,result.GetAddressOf(),wait,20000)&&result&&SUCCEEDED(result.As(&spot))&&
               SUCCEEDED(spot->get_Coordinate(&point))&&point&&
               SUCCEEDED(point->get_Latitude(&latitude))&&SUCCEEDED(point->get_Longitude(&longitude))&&
               abs(latitude)<=90&&abs(longitude)<=180&&(latitude||longitude);
        }
        WindowsDeleteString(key);
    }
    RoUninitialize();
    return ok;
}
static Track sample(Manager* mgr,State& s,const Track& last,const Task& cmd){
    ComPtr<Session> session;
    if(!mgr||FAILED(mgr->Current(&session))||!session)return {};
    Track t;t.source=get(session.Get(),&Session::Source);
    ComPtr<Playback> play;ComPtr<Controls> controls;
    int status=0;
    if(FAILED(session->Info(&play))||!play||FAILED(play->Status(&status))||status<4)return {};
    t.playing=status==4;
    boolean playOk=0,pauseOk=0,toggleOk=0;
    if(SUCCEEDED(play->Buttons(&controls))&&controls){
        boolean next=0,prev=0,seek=0;
        controls->Previous(&prev);controls->Next(&next);controls->Toggle(&toggleOk);
        controls->Play(&playOk);controls->Pause(&pauseOk);
        controls->Seek(&seek);
        t.previous=prev;t.next=next;t.seek=seek;t.toggle=toggleOk||(t.playing?pauseOk:playOk);
    }
    ComPtr<Operation<Metadata*>> op;ComPtr<Metadata> data;
    if(FAILED(session->Properties(&op))||!finish(op.Get(),data.GetAddressOf(),s)||!data)return {};
    t.title=get(data.Get(),&Metadata::Title);t.artist=get(data.Get(),&Metadata::Artist);
    if(t.artist.empty())t.artist=get(data.Get(),&Metadata::AlbumArtist);
    if(t.title.empty())return {};
    if(cmd.cmd&&t.source==cmd.source&&t.title==cmd.title&&!s.exit){
        ComPtr<Operation<boolean>> action;
        if(cmd.cmd==Previous&&t.previous)session->Previous(&action);
        if(cmd.cmd==Next&&t.next)session->Next(&action);
        if(cmd.cmd==Toggle&&t.toggle){
            if(toggleOk)session->Toggle(&action);
            else if(t.playing)session->Pause(&action);
            else session->Play(&action);
        }
        if(cmd.cmd==Seek&&t.seek){
            ComPtr<Timeline> line;INT64 start=0;
            if(SUCCEEDED(session->Time(&line))&&line&&SUCCEEDED(line->Start(&start)))session->Seek(start+INT64(max(0.,cmd.at)*1e7),&action);
        }
        boolean ok=0;
        if(action&&finish(action.Get(),&ok,s)&&ok&&cmd.cmd==Toggle)t.playing=!t.playing;
    }
    // Players often name the song first and send the cover later, so ask again until it comes.
    const bool same=t.source==last.source&&t.title==last.title&&t.artist==last.artist;
    t.art=same&&last.art?last.art:cover(data.Get(),s);
    if(s.detail)t.large=same&&last.large?last.large:cover(data.Get(),s,true);
    ComPtr<Timeline> time;
    t.sampled=GetTickCount64();
    if(SUCCEEDED(session->Time(&time))&&time){
        INT64 start=0,end=0,pos=0,updated=0;
        time->Start(&start);time->End(&end);time->Position(&pos);time->Updated(&updated);
        t.duration=clamp((double(end)-start)/1e7,0.,864000.);
        t.position=(double(pos)-start)/1e7;
        FILETIME ft{};GetSystemTimeAsFileTime(&ft);
        double delta=(double((UINT64(ft.dwHighDateTime)<<32)|ft.dwLowDateTime)-updated)/1e7;
        if(t.playing&&delta>0&&delta<t.duration)t.position+=delta;
    }
    return t;
}
static void watch(shared_ptr<State> s){
    if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))return;
    {
        auto mgr=manager(*s);
        Track last;
        while(mgr&&!s->exit){
            Task cmd{};
            {lock_guard lock(s->guard);if(!s->commands.empty()){cmd=move(s->commands.front());s->commands.pop_front();}}
            auto t=sample(mgr.Get(),*s,last,cmd);
            if(t.active()||last.active()){
                last=t;
                lock_guard lock(s->guard);s->current=move(t);
                if(!s->exit)PostMessageW(s->target,WM_APP+24,0,0);
            }
            if(s->exit)break;
            {lock_guard lock(s->guard);if(!s->commands.empty())continue;}
            WaitForSingleObject(s->wake,cmd.cmd?160:last.playing?1350:2600);
        }
    }
    RoUninitialize();
}
void start(HWND w){
    if(state)return;
    auto s=make_shared<State>();s->target=w;
    if(!s->wake)return;
    try{thread(watch,s).detach();state=move(s);}catch(const system_error&){}
}
void stop(){
    if(!state)return;
    {lock_guard lock(state->guard);state->exit=true;SetEvent(state->wake);}
    state.reset();
}
void detail(bool on){if(state&&state->detail.exchange(on)!=on&&on)SetEvent(state->wake);}
void request(int cmd,const Track& shown,double at){
    if(!state||!shown.active())return;
    lock_guard lock(state->guard);
    if(state->commands.size()>=3)return;
    state->commands.push_back({cmd,shown.source,shown.title,at});SetEvent(state->wake);
}
bool read(Track& value){
    if(!state)return false;
    lock_guard lock(state->guard);value=state->current;return true;
}
}
