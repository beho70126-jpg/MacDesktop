#pragma once
#include <d3d11.h>
#include <d3d10.h>
#include <dxgi.h>
#include "record.h"
// Shows a film or a GIF straight from the video card: it decodes, scales and paints the window.
// The program itself touches a picture only once in two seconds, for the glass of the dock.
namespace walls {
struct Card {
    recorder::Media mf;bool started=false;
    ID3D11Device* dev=nullptr;ID3D11DeviceContext* ctx=nullptr;IDXGISwapChain* chain=nullptr;
    ID3D11VideoDevice* video=nullptr;ID3D11VideoContext* work=nullptr;ID3D11VideoProcessorEnumerator* kinds=nullptr;ID3D11VideoProcessor* scaler=nullptr;
    ID3D11Texture2D* back=nullptr;ID3D11Texture2D* copy=nullptr;ID3D11Texture2D* sheet=nullptr;ID3D11VideoProcessorOutputView* out=nullptr;
    IMFDXGIDeviceManager* manager=nullptr;IMFSourceReader* reader=nullptr;
    int w=0,h=0,fw=0,fh=0,seenW=0,seenH=0;bool waiting=false;double copied=-1e9;
    static constexpr DWORD first=DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
    ~Card(){close();if(started)mf.shut();}
    void close(){
        drop(reader);drop(manager);drop(sheet);drop(out);drop(copy);drop(back);drop(scaler);drop(kinds);drop(work);drop(video);drop(chain);
        if(ctx){ctx->ClearState();ctx->Flush();}
        drop(ctx);drop(dev);fw=fh=0;waiting=false;copied=-1e9;
    }
    bool open(HWND window,int width,int height){
        close();w=width;h=height;
        static const HMODULE lib=LoadLibraryExW(L"d3d11.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto make=recorder::Media::find<decltype(&D3D11CreateDevice)>(lib,"D3D11CreateDevice");
        if(!make||FAILED(make(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_VIDEO_SUPPORT|D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&dev,nullptr,&ctx)))return false;
        ID3D10Multithread* many=nullptr;if(SUCCEEDED(dev->QueryInterface(__uuidof(ID3D10Multithread),reinterpret_cast<void**>(&many))))many->SetMultithreadProtected(TRUE);
        drop(many);
        IDXGIDevice1* gi=nullptr;IDXGIAdapter* adapter=nullptr;IDXGIFactory* factory=nullptr;
        DXGI_SWAP_CHAIN_DESC d{};d.BufferDesc.Width=w;d.BufferDesc.Height=h;d.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;
        // The older way of presenting: ordinary painting may take the window over again at any moment.
        d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;d.BufferCount=1;d.OutputWindow=window;d.Windowed=TRUE;d.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
        D3D11_TEXTURE2D_DESC t{};
        bool ok=SUCCEEDED(dev->QueryInterface(__uuidof(IDXGIDevice1),reinterpret_cast<void**>(&gi)))&&SUCCEEDED(gi->GetAdapter(&adapter))&&
            SUCCEEDED(adapter->GetParent(__uuidof(IDXGIFactory),reinterpret_cast<void**>(&factory)))&&SUCCEEDED(factory->CreateSwapChain(dev,&d,&chain))&&
            SUCCEEDED(chain->GetBuffer(0,__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&back)))&&
            SUCCEEDED(dev->QueryInterface(__uuidof(ID3D11VideoDevice),reinterpret_cast<void**>(&video)))&&SUCCEEDED(ctx->QueryInterface(__uuidof(ID3D11VideoContext),reinterpret_cast<void**>(&work)));
        if(gi)gi->SetMaximumFrameLatency(1);
        if(ok){back->GetDesc(&t);t.Usage=D3D11_USAGE_STAGING;t.BindFlags=0;t.MiscFlags=0;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ok=SUCCEEDED(dev->CreateTexture2D(&t,nullptr,&copy));}
        drop(factory);drop(adapter);drop(gi);return ok;
    }
    // Prepares for frames of this size: the middle that covers the whole screen is shown.
    // vw and vh: the part with a picture, a decoder adds spare rows below it.
    bool fit(int width,int height,int vw,int vh,bool yuv){
        if(fw==width&&fh==height&&seenW==vw&&seenH==vh)return true;
        seenW=vw=clamp(vw,1,max(1,width));seenH=vh=clamp(vh,1,max(1,height));
        drop(out);drop(scaler);drop(kinds);fw=width;fh=height;
        D3D11_VIDEO_PROCESSOR_CONTENT_DESC c{};c.InputFrameFormat=D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;c.InputFrameRate=c.OutputFrameRate={60,1};
        c.InputWidth=fw;c.InputHeight=fh;c.OutputWidth=w;c.OutputHeight=h;c.Usage=D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
        D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC v{};v.ViewDimension=D3D11_VPOV_DIMENSION_TEXTURE2D;UINT can=0;
        if(fw<1||fh<1||FAILED(video->CreateVideoProcessorEnumerator(&c,&kinds))||FAILED(kinds->CheckVideoProcessorFormat(yuv?DXGI_FORMAT_NV12:DXGI_FORMAT_B8G8R8A8_UNORM,&can))||
           !(can&D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_INPUT)||FAILED(video->CreateVideoProcessor(kinds,0,&scaler))||FAILED(video->CreateVideoProcessorOutputView(back,kinds,&v,&out))){fw=fh=0;return false;}
        const double k=min(double(vw)/w,double(vh)/h);const int cw=max(1,int(w*k)),ch=max(1,int(h*k));
        RECT from{(vw-cw)/2,(vh-ch)/2,(vw-cw)/2+cw,(vh-ch)/2+ch},to{0,0,w,h};
        work->VideoProcessorSetStreamFrameFormat(scaler,0,D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);
        work->VideoProcessorSetStreamAutoProcessingMode(scaler,0,FALSE);
        work->VideoProcessorSetStreamSourceRect(scaler,0,TRUE,&from);work->VideoProcessorSetStreamDestRect(scaler,0,TRUE,&to);
        work->VideoProcessorSetOutputTargetRect(scaler,TRUE,&to);
        D3D11_VIDEO_PROCESSOR_COLOR_SPACE full{},film{};film.YCbCr_Matrix=fh>=720;film.Nominal_Range=D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_16_235;
        work->VideoProcessorSetStreamColorSpace(scaler,0,yuv?&film:&full);work->VideoProcessorSetOutputColorSpace(scaler,&full);
        return true;
    }
    bool show(ID3D11Texture2D* picture,UINT index){
        D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC v{};v.ViewDimension=D3D11_VPIV_DIMENSION_TEXTURE2D;v.Texture2D.ArraySlice=index;
        ID3D11VideoProcessorInputView* in=nullptr;D3D11_VIDEO_PROCESSOR_STREAM one{};one.Enable=TRUE;
        bool ok=SUCCEEDED(video->CreateVideoProcessorInputView(picture,kinds,&v,&in));one.pInputSurface=in;
        ok=ok&&SUCCEEDED(work->VideoProcessorBlt(scaler,out,0,1,&one));drop(in);if(!ok)return false;
        if(!waiting&&motion::now()-copied>1900){ctx->CopyResource(copy,back);waiting=true;copied=motion::now();}
        return SUCCEEDED(chain->Present(1,0));
    }
    // The picture for the glass, once the card has it ready. Never waits.
    template<class F>void fetch(F use){
        D3D11_MAPPED_SUBRESOURCE m{};
        if(!waiting||motion::now()-copied<60||FAILED(ctx->Map(copy,0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&m)))return;
        use(static_cast<const BYTE*>(m.pData),int(m.RowPitch));ctx->Unmap(copy,0);waiting=false;
    }
    // One picture from the memory of the program, for GIF.
    bool put(const uint32_t* px,int width,int height){
        if(!sheet||fw!=width||fh!=height){
            drop(sheet);D3D11_TEXTURE2D_DESC t{};t.Width=width;t.Height=height;t.MipLevels=t.ArraySize=1;t.Format=DXGI_FORMAT_B8G8R8A8_UNORM;t.SampleDesc.Count=1;
            t.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
            if(FAILED(dev->CreateTexture2D(&t,nullptr,&sheet))||!fit(width,height,width,height,false))return false;
        }
        ctx->UpdateSubresource(sheet,0,nullptr,px,width*4,0);return show(sheet,0);
    }
    bool load(const wstring& file){
        auto make=recorder::Media::find<decltype(&MFCreateDXGIDeviceManager)>(mf.plat,"MFCreateDXGIDeviceManager");UINT token=0;
        if(!mf.ok()||!mf.reader||!mf.attributes||!make)return false;
        if(!started&&!(started=SUCCEEDED(mf.start(MF_VERSION,MFSTARTUP_LITE))))return false;
        if(FAILED(make(&token,&manager))||FAILED(manager->ResetDevice(dev,token)))return false;
        IMFAttributes* a=nullptr;IMFMediaType* to=nullptr;
        bool ok=SUCCEEDED(mf.attributes(&a,3))&&SUCCEEDED(a->SetUnknown(MF_SOURCE_READER_D3D_MANAGER,manager))&&SUCCEEDED(a->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING,TRUE))&&
            SUCCEEDED(a->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS,TRUE))&&SUCCEEDED(mf.reader(file.c_str(),a,&reader))&&
            SUCCEEDED(reader->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS),FALSE))&&SUCCEEDED(reader->SetStreamSelection(first,TRUE))&&SUCCEEDED(mf.type(&to))&&
            SUCCEEDED(to->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video))&&SUCCEEDED(to->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_NV12))&&SUCCEEDED(reader->SetCurrentMediaType(first,nullptr,to))&&size();
        drop(to);drop(a);return ok;
    }
    bool size(){
        IMFMediaType* now=nullptr;IMFMediaType* from=nullptr;UINT64 s=0,plain=0;MFVideoArea area{};
        bool ok=SUCCEEDED(reader->GetCurrentMediaType(first,&now))&&SUCCEEDED(now->GetUINT64(MF_MT_FRAME_SIZE,&s));int vw=int(s>>32),vh=int(s&0xffffffff);
        for(IMFMediaType* t:{SUCCEEDED(reader->GetNativeMediaType(first,0,&from))?from:nullptr,now})if(t){
            if(SUCCEEDED(t->GetBlob(MF_MT_MINIMUM_DISPLAY_APERTURE,reinterpret_cast<UINT8*>(&area),sizeof(area),nullptr))&&area.Area.cx>0&&area.Area.cy>0){vw=min<int>(vw,area.Area.cx);vh=min<int>(vh,area.Area.cy);}
            else if(SUCCEEDED(t->GetUINT64(MF_MT_FRAME_SIZE,&plain))){vw=min(vw,int(plain>>32));vh=min(vh,int(plain&0xffffffff));}
        }
        drop(from);drop(now);return ok&&fit(int(s>>32),int(s&0xffffffff),vw,vh,true);
    }
    void seek(LONGLONG at){PROPVARIANT v{};v.vt=VT_I8;v.hVal.QuadPart=at;reader->SetCurrentPosition(GUID_NULL,v);}
    enum Result {Failed,Ended,Frame};
    Result next(LONGLONG& time,IMFSample*& sample){
        for(int tries=0;tries<200;tries++){
            DWORD flags=0;sample=nullptr;
            if(FAILED(reader->ReadSample(first,0,nullptr,&flags,&time,&sample))||(flags&MF_SOURCE_READERF_ERROR)||((flags&MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)&&!size())){drop(sample);return Failed;}
            if(flags&MF_SOURCE_READERF_ENDOFSTREAM){drop(sample);return Ended;}
            if(sample)return Frame;
        }
        return Failed;
    }
    bool show(IMFSample* sample){
        IMFMediaBuffer* buffer=nullptr;IMFDXGIBuffer* held=nullptr;ID3D11Texture2D* picture=nullptr;UINT index=0;
        bool ok=SUCCEEDED(sample->GetBufferByIndex(0,&buffer))&&SUCCEEDED(buffer->QueryInterface(__uuidof(IMFDXGIBuffer),reinterpret_cast<void**>(&held)))&&
            SUCCEEDED(held->GetResource(__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&picture)))&&SUCCEEDED(held->GetSubresourceIndex(&index))&&show(picture,index);
        drop(picture);drop(held);drop(buffer);return ok;
    }
};
}