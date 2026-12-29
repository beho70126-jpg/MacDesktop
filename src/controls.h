#pragma once
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wlanapi.h>
#include <bluetoothapis.h>
#include <physicalmonitorenumerationapi.h>
#include <highlevelmonitorconfigurationapi.h>
#include <ntddvdeo.h>
// What the control centre switches. Slow or rare things only, nothing here runs by itself.

// Monitors answer in 50 ms at best, so they are asked on another thread and the newest wish wins.
struct Brightness {
    atomic<int> level=-1; // percent, or -1 when the screen does not allow it
    atomic<int> wish=-1;
    atomic<bool> busy=false;
    int failed=0;
    static int laptop(int set){
        HANDLE h=CreateFileW(L"\\\\.\\LCD",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
        if(h==INVALID_HANDLE_VALUE)return -1;
        DISPLAY_BRIGHTNESS b{3,BYTE(max(0,set)),BYTE(max(0,set))};DWORD n=0;int now=-1;
        if(set>=0)DeviceIoControl(h,IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS,&b,sizeof(b),nullptr,0,&n,nullptr);
        if(DeviceIoControl(h,IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS,nullptr,0,&b,sizeof(b),&n,nullptr)&&n>=sizeof(b))
            now=b.ucDisplayPolicy==2?b.ucDCBrightness:b.ucACBrightness;
        CloseHandle(h);return now;
    }
    static int monitor(int set){
        HMONITOR screen=screen::monitor();DWORD count=0;int now=-1;
        if(!GetNumberOfPhysicalMonitorsFromHMONITOR(screen,&count)||!count)return -1;
        vector<PHYSICAL_MONITOR> list(count);
        if(!GetPhysicalMonitorsFromHMONITOR(screen,count,list.data()))return -1;
        for(auto& m:list){
            DWORD low=0,cur=0,high=0;
            if(now>=0||!GetMonitorBrightness(m.hPhysicalMonitor,&low,&cur,&high)||high<=low)continue;
            now=lround((cur-low)*100./(high-low));
            if(set>=0&&SetMonitorBrightness(m.hPhysicalMonitor,low+MulDiv(high-low,set,100)))now=set;
        }
        DestroyPhysicalMonitors(count,list.data());return now;
    }
    // Reads the level, or sets it when percent is given. The window gets a message afterwards.
    void ask(HWND notify,UINT message,int percent=-1){
        if(percent>=0){wish=percent;level=percent;}
        else if(failed>2)return;
        if(busy.exchange(true))return;
        try{
            thread([this,notify,message]{
                for(int set=wish.exchange(-1);;){
                    int now=screen::second?-1:laptop(set);if(now<0)now=monitor(set);
                    if(set<0){if(now<0)failed++;level=now;}
                    set=wish.exchange(-1);
                    if(set>=0)continue;
                    busy=false;
                    // A wish that came right before the end must not be lost.
                    if(wish<0||busy.exchange(true))break;
                    set=wish.exchange(-1);
                }
                PostMessageW(notify,message,0,0);
            }).detach();
        }catch(const system_error&){busy=false;}
    }
};
static Brightness brightness;

// The "power mode" of Windows Settings. The functions have no header, so they are looked up.
struct PowerMode {
    static constexpr GUID saver={0x961cc777,0x2547,0x4f9d,{0x81,0x74,0x7d,0x86,0x18,0x1b,0x8a,0x7a}};
    GUID before{};
    template<class F>static F find(const char* name){
        static auto lib=LoadLibraryExW(L"powrprof.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        return lib?reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(lib,name))):nullptr;
    }
    static bool read(GUID& g){
        static auto get=find<DWORD(WINAPI*)(GUID*)>("PowerGetActualOverlayScheme");
        return get&&get(&g)==ERROR_SUCCESS;
    }
    static bool saving(){GUID g;return read(g)&&g==saver;}
    bool toggle(){
        static auto set=find<DWORD(WINAPI*)(GUID)>("PowerSetActiveOverlayScheme");
        GUID now;if(!set||!read(now))return false;
        GUID next=now==saver?before:saver;
        if(!(now==saver))before=now;
        return set(next)==ERROR_SUCCESS&&read(now)&&now==next;
    }
};
static PowerMode powerMode;
static bool awake=false;
static void keepAwake(bool on){
    awake=on;SetThreadExecutionState(ES_CONTINUOUS|(on?ES_SYSTEM_REQUIRED|ES_DISPLAY_REQUIRED:0));
}

// Windows has no documented call that chooses the default device. This one is unchanged since Windows 7.
struct PolicyConfig : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE unused0()=0;virtual HRESULT STDMETHODCALLTYPE unused1()=0;
    virtual HRESULT STDMETHODCALLTYPE unused2()=0;virtual HRESULT STDMETHODCALLTYPE unused3()=0;
    virtual HRESULT STDMETHODCALLTYPE unused4()=0;virtual HRESULT STDMETHODCALLTYPE unused5()=0;
    virtual HRESULT STDMETHODCALLTYPE unused6()=0;virtual HRESULT STDMETHODCALLTYPE unused7()=0;
    virtual HRESULT STDMETHODCALLTYPE unused8()=0;virtual HRESULT STDMETHODCALLTYPE unused9()=0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR id,ERole role)=0;
};
struct Mixer {
    struct Output {wstring id,name;bool now;};
    struct App {wstring name;float level=0;vector<ISimpleAudioVolume*> parts;wstring path;};
    vector<Output> outputs;
    vector<App> apps;
    void clear(){for(auto& a:apps)for(auto p:a.parts)p->Release();apps.clear();outputs.clear();}
    static map<DWORD,wstring> processes(){
        map<DWORD,wstring> out;HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
        if(snap==INVALID_HANDLE_VALUE)return out;
        PROCESSENTRY32W e{sizeof(e)};
        if(Process32FirstW(snap,&e))do out[e.th32ProcessID]=e.szExeFile;while(Process32NextW(snap,&e));
        CloseHandle(snap);return out;
    }
    void sessions(IMMDevice* device){
        IAudioSessionManager2* manager=nullptr;IAudioSessionEnumerator* list=nullptr;int count=0;
        if(SUCCEEDED(device->Activate(__uuidof(IAudioSessionManager2),CLSCTX_ALL,nullptr,(void**)&manager))&&
           SUCCEEDED(manager->GetSessionEnumerator(&list)))list->GetCount(&count);
        auto names=processes();
        for(int i=0;i<count&&i<200;i++){
            IAudioSessionControl* one=nullptr;IAudioSessionControl2* more=nullptr;ISimpleAudioVolume* v=nullptr;
            AudioSessionState state=AudioSessionStateExpired;DWORD pid=0;float level=0;
            if(SUCCEEDED(list->GetSession(i,&one))&&SUCCEEDED(one->GetState(&state))&&state!=AudioSessionStateExpired&&
               SUCCEEDED(one->QueryInterface(IID_PPV_ARGS(&more)))&&SUCCEEDED(one->QueryInterface(IID_PPV_ARGS(&v)))&&
               SUCCEEDED(v->GetMasterVolume(&level))){
                more->GetProcessId(&pid);
                bool system=more->IsSystemSoundsSession()==S_OK;
                wstring name=system?ru(L"Звуки Windows"):names.count(pid)?stem(names[pid]):L"";
                if(!name.empty()&&pid!=GetCurrentProcessId()){
                    CharUpperBuffW(name.data(),1);
                    auto it=find_if(apps.begin(),apps.end(),[&](auto& a){return a.name==name;});
                    if(it==apps.end()){
                        wchar_t file[1024]=L"";DWORD size=1024; // the icon comes from the file of the program
                        if(auto p=system?nullptr:OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid)){if(!QueryFullProcessImageNameW(p,0,file,&size))*file=0;CloseHandle(p);}
                        apps.push_back({name,level,{},file});it=apps.end()-1;
                    }
                    it->level=max(it->level,level);it->parts.push_back(v);v=nullptr;
                }
            }
            drop(v);drop(more);drop(one);
        }
        drop(list);drop(manager);
        stable_partition(apps.begin(),apps.end(),[](auto& a){return a.name!=ru(L"Звуки Windows");});
    }
    void load(){
        clear();
        IMMDeviceEnumerator* all=nullptr;IMMDeviceCollection* list=nullptr;IMMDevice* device=nullptr;wstring now;
        if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&all))))return;
        PWSTR id=nullptr;UINT count=0;
        if(SUCCEEDED(all->GetDefaultAudioEndpoint(eRender,eMultimedia,&device))){
            if(SUCCEEDED(device->GetId(&id)))now=id;
            CoTaskMemFree(id);sessions(device);drop(device);
        }
        if(SUCCEEDED(all->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&list)))list->GetCount(&count);
        for(UINT i=0;i<count&&i<16;i++){
            IPropertyStore* store=nullptr;PROPVARIANT v;PropVariantInit(&v);id=nullptr;
            if(SUCCEEDED(list->Item(i,&device))&&SUCCEEDED(device->GetId(&id))&&SUCCEEDED(device->OpenPropertyStore(STGM_READ,&store))&&
               SUCCEEDED(store->GetValue(PKEY_Device_FriendlyName,&v))&&v.vt==VT_LPWSTR)outputs.push_back({id,v.pwszVal,now==id});
            PropVariantClear(&v);CoTaskMemFree(id);drop(store);drop(device);
        }
        drop(list);drop(all);
    }
    void set(int i,float v){
        if(i<0||i>=int(apps.size()))return;
        apps[i].level=clamp(v,0.f,1.f);
        for(auto p:apps[i].parts)p->SetMasterVolume(apps[i].level,nullptr);
    }
    static bool choose(const wstring& id){
        static const CLSID type={0x870af99c,0x171d,0x4f9e,{0xaf,0x0d,0xe6,0x3d,0xf4,0x0c,0x2b,0xc9}};
        static const IID face={0xf8679f50,0x850a,0x41cf,{0x9c,0x72,0x43,0x0f,0x29,0x02,0x90,0xc8}};
        PolicyConfig* config=nullptr;
        if(FAILED(CoCreateInstance(type,nullptr,CLSCTX_ALL,face,(void**)&config)))return false;
        bool ok=true;
        for(auto role:{eConsole,eMultimedia,eCommunications})ok=SUCCEEDED(config->SetDefaultEndpoint(id.c_str(),role))&&ok;
        drop(config);return ok;
    }
};
static Mixer mixer;

struct Wifi {
    struct Net {wstring name,profile;int signal;bool now,locked;DOT11_BSS_TYPE kind;};
    vector<Net> nets;
    bool present=false,denied=false;
    GUID card{};
    // Known networks connect here. A new one needs its password, and that is asked by Windows itself.
    void read(){
        nets.clear();present=denied=false;
        HANDLE h=nullptr;DWORD version=0;WLAN_INTERFACE_INFO_LIST* cards=nullptr;WLAN_AVAILABLE_NETWORK_LIST* list=nullptr;
        if(WlanOpenHandle(2,nullptr,&version,&h))return;
        if(!WlanEnumInterfaces(h,nullptr,&cards)&&cards->dwNumberOfItems){
            present=true;card=cards->InterfaceInfo[0].InterfaceGuid;
            WlanScan(h,&card,nullptr,nullptr,nullptr); // the answer is ready for the next look
            DWORD e=WlanGetAvailableNetworkList(h,&card,0,nullptr,&list);
            denied=e==ERROR_ACCESS_DENIED;
            if(!e)for(DWORD i=0;i<list->dwNumberOfItems;i++){
                auto& n=list->Network[i];wchar_t name[64]{};
                if(!n.dot11Ssid.uSSIDLength||!MultiByteToWideChar(CP_UTF8,0,(const char*)n.dot11Ssid.ucSSID,n.dot11Ssid.uSSIDLength,name,63))continue;
                bool now=n.dwFlags&WLAN_AVAILABLE_NETWORK_CONNECTED;
                auto old=find_if(nets.begin(),nets.end(),[&](auto& o){return o.name==name;});
                if(old!=nets.end()){
                    old->now=old->now||now;old->signal=max(old->signal,int(n.wlanSignalQuality));
                    if(old->profile.empty())old->profile=n.strProfileName;
                }else nets.push_back({name,n.strProfileName,int(n.wlanSignalQuality),now,bool(n.bSecurityEnabled),n.dot11BssType});
            }
        }
        sort(nets.begin(),nets.end(),[](auto& a,auto& b){return a.now!=b.now?a.now:a.signal>b.signal;});
        if(list)WlanFreeMemory(list);
        if(cards)WlanFreeMemory(cards);
        WlanCloseHandle(h,nullptr);
    }
    bool join(const Net& n){
        if(n.profile.empty())return false;
        HANDLE h=nullptr;DWORD version=0;if(WlanOpenHandle(2,nullptr,&version,&h))return false;
        WLAN_CONNECTION_PARAMETERS p{};p.wlanConnectionMode=wlan_connection_mode_profile;p.strProfile=n.profile.c_str();p.dot11BssType=n.kind;
        bool ok=!WlanConnect(h,&card,&p,nullptr);
        WlanCloseHandle(h,nullptr);return ok;
    }
};
static Wifi wifi;
struct Bluetooth {
    struct Device {wstring name;bool on;};
    vector<Device> devices;
    static bool present(){
        BLUETOOTH_FIND_RADIO_PARAMS p{sizeof(p)};HANDLE radio=nullptr;
        auto h=BluetoothFindFirstRadio(&p,&radio);
        if(!h)return false;
        CloseHandle(radio);BluetoothFindRadioClose(h);return true;
    }
    void read(){
        devices.clear();
        BLUETOOTH_DEVICE_SEARCH_PARAMS p{};p.dwSize=sizeof(p);p.fReturnAuthenticated=p.fReturnRemembered=p.fReturnConnected=TRUE;
        BLUETOOTH_DEVICE_INFO d{};d.dwSize=sizeof(d);
        auto h=BluetoothFindFirstDevice(&p,&d);
        if(!h)return;
        do if(*d.szName)devices.push_back({d.szName,bool(d.fConnected)});while(devices.size()<12&&BluetoothFindNextDevice(h,&d));
        BluetoothFindDeviceClose(h);
        stable_partition(devices.begin(),devices.end(),[](auto& x){return x.on;});
    }
};
static Bluetooth bluetooth;
