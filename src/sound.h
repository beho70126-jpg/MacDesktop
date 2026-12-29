#pragma once
#include <atomic>
// Core Audio invokes callbacks on its own thread. No drawing or COM calls there.
struct VolumeWatch final : IAudioEndpointVolumeCallback {
    atomic<ULONG> refs{1};
    atomic<HWND> recipient{nullptr};
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(iid==IID_IUnknown||iid==__uuidof(IAudioEndpointVolumeCallback)){
            *out=static_cast<IAudioEndpointVolumeCallback*>(this);AddRef();return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release()override{ULONG n=--refs;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA v)override{
        if(auto w=recipient.load();w&&v)
            PostMessageW(w,WM_APP+25,WPARAM(lround(v->fMasterVolume*10000)),v->bMuted);
        return S_OK;
    }
};
// The MSYS2 headers only name this interface.
struct PeakMeter : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float*)=0;
};
static const IID peakMeterId={0xc02216f6,0x8c67,0x4b5b,{0x9d,0x00,0xd0,0x08,0xe7,0x3e,0x00,0x64}};
struct AudioDevice {
    VolumeWatch* watch=nullptr;
    PeakMeter* meter=nullptr;
    bool headphones=false; // the device in changed
    // How loud the computer plays now, or -1.
    float peak(){float v=0;return meter&&SUCCEEDED(meter->GetPeakValue(&v))?v:-1;}
    IAudioEndpointVolume* endpoint=nullptr;
    wstring id;
    double nextCheck=0;
    wstring changed; // name of a newly chosen output device, for the capsule
    void clear(){
        if(watch){
            watch->recipient=nullptr;
            if(endpoint)endpoint->UnregisterControlChangeNotify(watch);
            watch->Release();watch=nullptr;
        }
        drop(meter);drop(endpoint);id.clear();
    }
    void attach(HWND window,double t,bool force=false){
        if(!force&&t<nextCheck)return;
        nextCheck=t+4000;
        IMMDeviceEnumerator* enumerator=nullptr;
        IMMDevice* device=nullptr;LPWSTR name=nullptr;
        if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&enumerator)))&&
            SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender,eMultimedia,&device))&&
            SUCCEEDED(device->GetId(&name))&&name){
            if(id!=name||!endpoint){
                IPropertyStore* store=nullptr;PROPVARIANT v;PropVariantInit(&v);
                static const PROPERTYKEY friendly={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};
                if(!id.empty()&&id!=name&&SUCCEEDED(device->OpenPropertyStore(STGM_READ,&store))&&
                   SUCCEEDED(store->GetValue(friendly,&v))&&v.vt==VT_LPWSTR){
                    changed=v.pwszVal;PropVariantClear(&v);
                    static const PROPERTYKEY form={{0x1da5d803,0xd492,0x4edd,{0x8c,0x23,0xe0,0xc0,0xff,0xee,0x7f,0x0e}},0};
                    headphones=SUCCEEDED(store->GetValue(form,&v))&&v.vt==VT_UI4&&(v.ulVal==3||v.ulVal==5); // headphones, headset
                }
                PropVariantClear(&v);drop(store);
                clear();
                if(SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,(void**)&endpoint))){
                    device->Activate(peakMeterId,CLSCTX_ALL,nullptr,(void**)&meter);
                    id=name;watch=new VolumeWatch;watch->recipient=window;
                    if(FAILED(endpoint->RegisterControlChangeNotify(watch))){
                        watch->Release();watch=nullptr;
                    }
                }
            }
        }else clear();
        CoTaskMemFree(name);drop(device);drop(enumerator);
    }
};
struct VolumeDisplay {
    static constexpr float width=352,height=94;
    float value=.65f;
    bool mute=false;
    double until=0;
    motion::Tween level;
    void set(float v,bool muted,double t,bool show){
        value=clamp(v,0.f,1.f);mute=muted;
        if(!show||!motion::options.desktop)level.snap(value);
        else level.aim(t,value,110);
        until=t+1800;
    }
    void draw(Canvas& c,double t){
        Box body{11,10,330,67};
        c.shadow(body,34,.26f);
        if(prefs.glass&&c.behind)glassPlate(c,body,33.5f,clearGlass);
        else{
            c.grad(body,34,0x526c94,0x182d50,.90f,.93f,true);
            c.box(body,34,white,.39f,1.1f);
            c.box({12,11,328,65},33,white,.08f,1.2f);
            c.line(47,11,298,11,.8f,white,.29f);
        }
        float v=level.value(t);
        c.sym(mute||value==0?0xe74f:value<.33?0xe993:value<.67?0xe994:0xe995,{23,19,47,48},25,white);
        for(int j=0;j<16;j++){
            float x=76+j*15.05f;
            c.box({x,41,13.2f,5},1,white,.19f);
            float part=clamp(16*v-j,0.f,1.f);
            if(part>0)c.box({x,41,13.2f*part,5},1,white,mute?.22f:1.f);
        }
    }
    int hit(float x,float y)const{
        if(y<16||y>71)return -1;
        return x>=21&&x<=68?1:x>=70&&x<=326?2:-1;
    }
};
static VolumeDisplay volume;
