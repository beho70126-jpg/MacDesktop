#pragma once
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmsystem.h>
// Recording of the screen (MP4, without sound) and of the microphone (WAV). Each runs on its own thread.
namespace recorder {
enum Kind {None,Screen,Voice};
struct State {atomic<int> kind=None;atomic<bool> stop=false;atomic<bool> failed=false;double from=0;wstring path;HWND notify=nullptr;UINT message=0;};
static State state;
static wstring clock(double now){int s=max(0,int((now-state.from)/1000));return to_wstring(s/60)+L":"+two(s%60);}
static void finished(bool ok){
    state.failed=!ok;state.kind=None;
    if(state.notify)PostMessageW(state.notify,state.message,ok,0);
}
// Media Foundation is missing in some editions of Windows, so it is loaded only when it is needed.
struct Media {
    HMODULE plat=LoadLibraryExW(L"mfplat.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32),write=LoadLibraryExW(L"mfreadwrite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    template<class F>static F find(HMODULE m,const char* name){return m?reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(m,name))):nullptr;}
    decltype(&MFStartup) start=find<decltype(&MFStartup)>(plat,"MFStartup");
    decltype(&MFShutdown) shut=find<decltype(&MFShutdown)>(plat,"MFShutdown");
    decltype(&MFCreateMediaType) type=find<decltype(&MFCreateMediaType)>(plat,"MFCreateMediaType");
    decltype(&MFCreateSample) sample=find<decltype(&MFCreateSample)>(plat,"MFCreateSample");
    decltype(&MFCreateMemoryBuffer) buffer=find<decltype(&MFCreateMemoryBuffer)>(plat,"MFCreateMemoryBuffer");
    decltype(&MFCreateSinkWriterFromURL) writer=find<decltype(&MFCreateSinkWriterFromURL)>(write,"MFCreateSinkWriterFromURL");
    decltype(&MFCreateAttributes) attributes=find<decltype(&MFCreateAttributes)>(plat,"MFCreateAttributes");
    decltype(&MFCreateSourceReaderFromURL) reader=find<decltype(&MFCreateSourceReaderFromURL)>(write,"MFCreateSourceReaderFromURL");
    bool ok()const{return start&&shut&&type&&sample&&buffer&&writer;}
    ~Media(){if(plat)FreeLibrary(plat);if(write)FreeLibrary(write);}
};
static bool film(const wstring& path,int w,int h,atomic<bool>& stop){
    constexpr int fps=30;w&=~1;h&=~1;Media mf;
    if(!mf.ok()||FAILED(mf.start(MF_VERSION,MFSTARTUP_LITE)))return false;
    IMFSinkWriter* writer=nullptr;IMFMediaType* out=nullptr;IMFMediaType* in=nullptr;DWORD stream=0;
    auto pair=[](UINT32 a,UINT32 b){return UINT64(a)<<32|b;};
    auto describe=[&](IMFMediaType* t,const GUID& kind){
        return SUCCEEDED(t->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video))&&SUCCEEDED(t->SetGUID(MF_MT_SUBTYPE,kind))&&
            SUCCEEDED(t->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive))&&SUCCEEDED(t->SetUINT64(MF_MT_FRAME_SIZE,pair(w,h)))&&
            SUCCEEDED(t->SetUINT64(MF_MT_FRAME_RATE,pair(fps,1)))&&SUCCEEDED(t->SetUINT64(MF_MT_PIXEL_ASPECT_RATIO,pair(1,1)));
    };
    bool ok=SUCCEEDED(mf.writer(path.c_str(),nullptr,nullptr,&writer))&&SUCCEEDED(mf.type(&out))&&SUCCEEDED(mf.type(&in))&&
        describe(out,MFVideoFormat_H264)&&SUCCEEDED(out->SetUINT32(MF_MT_AVG_BITRATE,max(3000000,int(w*double(h)*fps*.13))))&&SUCCEEDED(writer->AddStream(out,&stream))&&
        describe(in,MFVideoFormat_RGB32)&&SUCCEEDED(in->SetUINT32(MF_MT_DEFAULT_STRIDE,w*4))&&SUCCEEDED(writer->SetInputMediaType(stream,in,nullptr))&&
        SUCCEEDED(writer->BeginWriting());
    HDC from=GetDC(nullptr),dc=CreateCompatibleDC(from);void* bits=nullptr;
    BITMAPINFO bm{};bm.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
    HBITMAP bmp=CreateDIBSection(dc,&bm,DIB_RGB_COLORS,&bits,nullptr,0);auto old=SelectObject(dc,bmp);ok=ok&&bits;
    const double begin=motion::now();double last=-1;
    while(ok&&!stop){
        double t=motion::now()-begin;
        BitBlt(dc,0,0,w,h,from,screen::here.x,screen::here.y,SRCCOPY);
        CURSORINFO cursor{sizeof(cursor)};
        if(GetCursorInfo(&cursor)&&(cursor.flags&CURSOR_SHOWING)){
            ICONINFO icon{};
            if(GetIconInfo(cursor.hCursor,&icon)){DrawIconEx(dc,cursor.ptScreenPos.x-screen::here.x-icon.xHotspot,cursor.ptScreenPos.y-screen::here.y-icon.yHotspot,cursor.hCursor,0,0,0,nullptr,DI_NORMAL);DeleteObject(icon.hbmMask);if(icon.hbmColor)DeleteObject(icon.hbmColor);}
        }
        GdiFlush();
        IMFMediaBuffer* buffer=nullptr;IMFSample* sample=nullptr;BYTE* data=nullptr;const DWORD size=DWORD(w)*h*4;
        ok=SUCCEEDED(mf.buffer(size,&buffer))&&SUCCEEDED(buffer->Lock(&data,nullptr,nullptr));
        if(ok){memcpy(data,bits,size);buffer->Unlock();}
        ok=ok&&SUCCEEDED(buffer->SetCurrentLength(size))&&SUCCEEDED(mf.sample(&sample))&&SUCCEEDED(sample->AddBuffer(buffer))&&
            SUCCEEDED(sample->SetSampleTime(LONGLONG(t*10000)))&&SUCCEEDED(sample->SetSampleDuration(10000000/fps))&&SUCCEEDED(writer->WriteSample(stream,sample));
        drop(sample);drop(buffer);last=t;
        double wait=begin+t+1000./fps-motion::now();if(wait>1)Sleep(DWORD(wait));
    }
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);ReleaseDC(nullptr,from);
    ok=ok&&last>=0&&SUCCEEDED(writer->Finalize());
    drop(in);drop(out);drop(writer);mf.shut();return ok;
}
static vector<BYTE> waveHead(DWORD bytes,DWORD rate){
    vector<BYTE> h;auto word=[&](DWORD v,int n){for(int i=0;i<n;i++)h.push_back(BYTE(v>>(8*i)));};auto tag=[&](const char* s){h.insert(h.end(),s,s+4);};
    tag("RIFF");word(36+bytes,4);tag("WAVE");tag("fmt ");word(16,4);word(1,2);word(1,2);word(rate,4);word(rate*2,4);word(2,2);word(16,2);tag("data");word(bytes,4);return h;
}
static bool listen(const wstring& path,atomic<bool>& stop){
    constexpr DWORD rate=44100;WAVEFORMATEX f{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};HWAVEIN in=nullptr;
    HANDLE wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);auto file=_wfopen(path.c_str(),L"wb");
    bool ok=wake&&file&&waveInOpen(&in,WAVE_MAPPER,&f,DWORD_PTR(wake),0,CALLBACK_EVENT)==MMSYSERR_NOERROR;
    vector<BYTE> data[4];WAVEHDR head[4]{};DWORD bytes=0;
    auto save=[&](const void* p,size_t n){ok=ok&&fwrite(p,1,n,file)==n;};
    if(ok){
        auto h=waveHead(0,rate);save(h.data(),h.size());
        for(int i=0;i<4;i++){data[i].resize(rate/5);head[i].lpData=LPSTR(data[i].data());head[i].dwBufferLength=DWORD(data[i].size());
            ok=ok&&!waveInPrepareHeader(in,&head[i],sizeof(WAVEHDR))&&!waveInAddBuffer(in,&head[i],sizeof(WAVEHDR));}
        ok=ok&&!waveInStart(in);
        // shortcut: stops after five hours, split the file if somebody needs more
        while(ok&&!stop&&bytes<1600000000u){
            WaitForSingleObject(wake,250);
            for(auto& h:head)if(h.dwFlags&WHDR_DONE){save(h.lpData,h.dwBytesRecorded);bytes+=h.dwBytesRecorded;if(ok)ok=!waveInAddBuffer(in,&h,sizeof(WAVEHDR));}
        }
        waveInReset(in);for(auto& h:head)waveInUnprepareHeader(in,&h,sizeof(WAVEHDR));
        waveInClose(in);
        auto done=waveHead(bytes,rate);ok=fseek(file,0,SEEK_SET)==0&&fwrite(done.data(),1,done.size(),file)==done.size()&&bytes>0;
    }
    if(file)ok=fclose(file)==0&&ok;
    if(wake)CloseHandle(wake);
    if(!bytes)DeleteFileW(path.c_str());
    return ok;
}
static bool start(Kind kind,const wstring& path,HWND notify,UINT message){
    int none=None;if(path.empty()||!state.kind.compare_exchange_strong(none,kind))return false;
    state.stop=false;state.path=path;state.from=motion::now();state.notify=notify;state.message=message;
    int w=screen::width(),h=screen::height();
    try{thread([=]{CoInitializeEx(nullptr,COINIT_MULTITHREADED);bool ok=kind==Screen?film(path,w,h,state.stop):listen(path,state.stop);CoUninitialize();finished(ok);}).detach();}
    catch(const system_error&){state.kind=None;return false;}
    return true;
}
// Called on exit: the file must be closed properly.
static void close(){state.notify=nullptr;state.stop=true;for(int i=0;i<150&&state.kind;i++)Sleep(20);}
}