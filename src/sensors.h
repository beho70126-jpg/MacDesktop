#pragma once
#include <iphlpapi.h>
#include <tlhelp32.h>
#include <pdh.h>
#include <pdhmsg.h>
// What the capsule tells about the computer. Everything here is read from Windows itself:
// no hooks, no memory of other programs.
static wstring amount(uint64_t bytes){
    if(bytes<1000000)return to_wstring(bytes/1000)+ru(L" КБ");
    if(bytes<1000000000)return to_wstring(bytes/1000000)+ru(L" МБ");
    auto tenths=bytes/100000000;return to_wstring(tenths/10)+point()+to_wstring(tenths%10)+ru(L" ГБ");
}
static bool processRuns(const wstring& file){
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snap==INVALID_HANDLE_VALUE)return true;
    PROCESSENTRY32W entry{sizeof(entry)};bool found=false;
    if(Process32FirstW(snap,&entry))do found=sameName(entry.szExeFile,file);while(!found&&Process32NextW(snap,&entry));
    CloseHandle(snap);return found;
}
// Browsers write an unfinished file with a name of their own into Downloads and do not say
// how long it will be, so only the amount is known.
struct Transfer {
    enum Event {Nothing,Started,Finished};
    wstring folder,name;
    uint64_t size=0;
    bool active=false,dirty=true;
    HANDLE watch=INVALID_HANDLE_VALUE;
    vector<wstring> old;  // unfinished files that were there before us
    ULONGLONG grown=0;    // when the size last changed
    bool shown()const{return active&&GetTickCount64()-grown<30000;} // a paused download is not worth the place
    static constexpr const wchar_t* masks[]={L"\\*.crdownload",L"\\*.part",L"\\*.partial",L"\\*.opdownload"};
    static wstring realName(const wstring& file){
        auto dot=file.rfind(L'.');wstring name=dot==wstring::npos?file:file.substr(0,dot);
        for(auto word:{L"Unconfirmed ",L"Nicht bestätigt ",L"Непідтверджений ",L"Nepotvrdené ",L"未确认 ",L"Не подтверждено ",L"Неподтвержденный "})if(name.starts_with(word))return L"";
        return name;
    }
    void start(const wstring& path){
        folder=path;
        if(folder.empty())return;
        watch=FindFirstChangeNotificationW(folder.c_str(),FALSE,FILE_NOTIFY_CHANGE_FILE_NAME);
        for(auto mask:masks){
            WIN32_FIND_DATAW d{};HANDLE h=FindFirstFileW((folder+mask).c_str(),&d);
            if(h!=INVALID_HANDLE_VALUE){do old.push_back(d.cFileName);while(FindNextFileW(h,&d));FindClose(h);}
        }
    }
    void stop(){if(watch!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(watch);watch=INVALID_HANDLE_VALUE;active=false;}
    // The file that has just taken the place of the unfinished one.
    wstring newest()const{
        WIN32_FIND_DATAW d{};wstring best;ULONGLONG last=0;
        FILETIME now;GetSystemTimeAsFileTime(&now);
        auto num=[](FILETIME f){return ULONGLONG(f.dwHighDateTime)<<32|f.dwLowDateTime;};
        HANDLE h=FindFirstFileW((folder+L"\\*").c_str(),&d);
        if(h==INVALID_HANDLE_VALUE)return best;
        do{
            auto when=max(num(d.ftLastWriteTime),num(d.ftCreationTime));
            if(!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&when>last&&num(now)-when<200000000ULL){last=when;best=d.cFileName;} // 20 s
        }while(FindNextFileW(h,&d));
        FindClose(h);return best;
    }
    Event update(){
        if(watch==INVALID_HANDLE_VALUE)return Nothing;
        while(WaitForSingleObject(watch,0)==WAIT_OBJECT_0){dirty=true;if(!FindNextChangeNotification(watch))break;}
        if(!dirty&&!active)return Nothing;
        dirty=false;
        uint64_t total=0,largest=0;bool any=false;wstring title=name;
        for(auto mask:masks){
            WIN32_FIND_DATAW d{};HANDLE h=FindFirstFileW((folder+mask).c_str(),&d);
            if(h==INVALID_HANDLE_VALUE)continue;
            do{
                if(find(old.begin(),old.end(),wstring(d.cFileName))!=old.end())continue;
                // The folder shows an old size while the file is being written, the file itself knows better.
                LARGE_INTEGER n{};
                HANDLE f=CreateFileW((folder+L"\\"+d.cFileName).c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                    nullptr,OPEN_EXISTING,0,nullptr);
                if(f!=INVALID_HANDLE_VALUE){GetFileSizeEx(f,&n);CloseHandle(f);}
                any=true;total+=n.QuadPart;
                if(uint64_t(n.QuadPart)>=largest){largest=n.QuadPart;title=realName(d.cFileName);}
            }while(FindNextFileW(h,&d));
            FindClose(h);
        }
        bool was=exchange(active,any);
        if(any){if(!was||total!=size)grown=GetTickCount64();size=total;name=title;return was?Nothing:Started;}
        if(!was)return Nothing;
        if(name.empty()||!exists(folder+L"\\"+name))name=newest();
        return name.empty()?Nothing:Finished; // a cancelled download leaves nothing behind
    }
};
static Transfer transfer;
// Windows itself keeps a list of the programs that use the microphone and the camera.
struct PrivacyWatch {
    bool mic=false,camera=false,armed=false;
    HKEY key=nullptr;
    HANDLE signal=nullptr;
    static bool used(HKEY parent,const wchar_t* child){
        ULONGLONG from=0,to=1;DWORD n=sizeof(from);
        return RegGetValueW(parent,child,L"LastUsedTimeStart",RRF_RT_REG_QWORD,nullptr,&from,&n)==0&&from&&
            (n=sizeof(to),RegGetValueW(parent,child,L"LastUsedTimeStop",RRF_RT_REG_QWORD,nullptr,&to,&n)==0)&&!to;
    }
    static bool scan(HKEY root,const wchar_t* what,bool files){
        HKEY h=nullptr;bool found=false;
        if(RegOpenKeyExW(root,what,0,KEY_READ,&h))return false;
        wchar_t name[512];
        for(DWORD i=0;!found;i++){
            DWORD len=512;if(RegEnumKeyExW(h,i,name,&len,nullptr,nullptr,nullptr,nullptr))break;
            if(!files&&!wcscmp(name,L"NonPackaged"))found=scan(h,name,true);
            // A program that crashed stays in the list forever, so look whether it still runs.
            else if(used(h,name))found=!files||processRuns(wstring(name).substr(wstring(name).rfind(L'#')+1));
        }
        RegCloseKey(h);return found;
    }
    bool update(){
        if(!key){
            RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore",
                0,KEY_READ|KEY_NOTIFY,&key);
            signal=CreateEventW(nullptr,FALSE,TRUE,nullptr);
        }
        // While something is in use look again now and then: a crash changes nothing in the list.
        static int turn=0;
        if(!key||!signal||(WaitForSingleObject(signal,0)!=WAIT_OBJECT_0&&!((mic||camera)&&++turn%12==0)))return false;
        RegNotifyChangeKeyValue(key,TRUE,REG_NOTIFY_CHANGE_LAST_SET|REG_NOTIFY_CHANGE_NAME,signal,TRUE);
        bool m=scan(key,L"microphone",false),c=scan(key,L"webcam",false);
        bool changed=m!=mic||c!=camera;mic=m;camera=c;return changed;
    }
    void stop(){if(key)RegCloseKey(key);if(signal)CloseHandle(signal);key=nullptr;signal=nullptr;mic=camera=false;}
};
static PrivacyWatch privacy;
struct NetWatch {
    static constexpr double least=500000; // bytes a second. Below that it is not a download
    DWORD last=0;
    double at=0,speed=0;
    int busy=0;
    bool shown()const{return busy>=2;}
    // One adapter is listed several times with its filters, so the busiest line counts, not the sum.
    static DWORD received(){
        ULONG size=0;GetIfTable(nullptr,&size,FALSE);
        vector<BYTE> buf(size+2048);size=ULONG(buf.size());
        auto table=reinterpret_cast<MIB_IFTABLE*>(buf.data());DWORD best=0;
        if(GetIfTable(table,&size,FALSE)==NO_ERROR)for(DWORD i=0;i<table->dwNumEntries;i++){
            auto& row=table->table[i];
            if((row.dwType==IF_TYPE_ETHERNET_CSMACD||row.dwType==IF_TYPE_IEEE80211)&&
               row.dwOperStatus>=IF_OPER_STATUS_CONNECTED)best=max(best,row.dwInOctets);
        }
        return best;
    }
    void take(DWORD now,double t){
        double dt=(t-at)/1000;
        if(at&&dt>0&&dt<10){
            speed=DWORD(now-last)/dt; // the counter wraps around at 4 GB
            busy=speed>=least?min(busy+1,4):max(0,busy-1);
        }
        last=now;at=t;
    }
    wstring text()const{
        double mb=speed/1e6;
        return mb<10?to_wstring(int(mb))+point()+to_wstring(int(mb*10)%10):to_wstring(int(mb));
    }
};
static NetWatch net;
// How busy the computer is, for the bar and the widget.
struct Load {
    ULONGLONG idle=0,all=0,ramTotal=0,ramUsed=0;
    int cpu=0,ram=0;
    double at=0;
    bool take(double t){
        if(at&&t-at<1900)return false;
        FILETIME i,k,u;if(!GetSystemTimes(&i,&k,&u))return false;
        auto num=[](FILETIME f){return ULONGLONG(f.dwHighDateTime)<<32|f.dwLowDateTime;};
        ULONGLONG free=num(i),total=num(k)+num(u); // the kernel time includes the idle one
        if(at&&total>all)cpu=clamp(int(100-(free-idle)*100/(total-all)),0,100);
        idle=free;all=total;at=t;
        MEMORYSTATUSEX m{sizeof(m)};
        if(GlobalMemoryStatusEx(&m)){ram=m.dwMemoryLoad;ramTotal=m.ullTotalPhys;ramUsed=m.ullTotalPhys-m.ullAvailPhys;}
        return true;
    }
    static wstring gigabytes(ULONGLONG n){auto tenths=n*10>>30;return to_wstring(tenths/10)+point()+to_wstring(tenths%10);}
};
static Load load;
// Busy share of the 3D engines of all graphics cards. Windows needs a while to collect it, so a thread does.
struct GpuLoad {
    atomic<int> value=-1;
    atomic<bool> busy=false;
    void sample(){
        if(busy.exchange(true))return;
        try{thread([this]{
            static PDH_HQUERY query=nullptr;static PDH_HCOUNTER counter=nullptr;static bool tried=false;
            if(!exchange(tried,true)&&(PdhOpenQueryW(nullptr,0,&query)||
                PdhAddEnglishCounterW(query,L"\\GPU Engine(*engtype_3D)\\Utilization Percentage",0,&counter)))counter=nullptr;
            DWORD bytes=0,n=0;
            if(counter&&!PdhCollectQueryData(query)&&PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&n,nullptr)==LONG(PDH_MORE_DATA)){
                vector<BYTE> room(bytes);auto list=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(room.data());
                if(!PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&n,list)){
                    double sum=0;for(DWORD i=0;i<n;i++)if(list[i].FmtValue.CStatus<2)sum+=list[i].FmtValue.doubleValue;
                    value=clamp(int(lround(sum)),0,100);
                }
            }
            busy=false;
        }).detach();}catch(const system_error&){busy=false;}
    }
};
static GpuLoad gpuLoad;
// Days from Monday, 0 to 6.
static int weekday(int y,int m,int d){
    static const int shift[]={0,3,2,5,0,3,5,1,4,6,2,4};
    if(m<3)y--;
    return (y+y/4-y/100+y/400+shift[m-1]+d+6)%7;
}
static int monthDays(int y,int m){return m==2?28+(y%4==0&&(y%100||y%400==0)):30+(m+(m>7))%2;}
namespace zones {
struct City {const wchar_t* name;const wchar_t* key;};
static const City cities[]={
    {ru(L"Москва"),L"Russian Standard Time"},{ru(L"Киев"),L"FLE Standard Time"},{ru(L"Минск"),L"Belarus Standard Time"},
    {ru(L"Екатеринбург"),L"Ekaterinburg Standard Time"},{ru(L"Новосибирск"),L"N. Central Asia Standard Time"},
    {ru(L"Владивосток"),L"Vladivostok Standard Time"},{ru(L"Ташкент"),L"West Asia Standard Time"},{ru(L"Тбилиси"),L"Georgian Standard Time"},
    {ru(L"Берлин"),L"W. Europe Standard Time"},{ru(L"Лондон"),L"GMT Standard Time"},{ru(L"Париж"),L"Romance Standard Time"},
    {ru(L"Стамбул"),L"Turkey Standard Time"},{ru(L"Каир"),L"Egypt Standard Time"},{ru(L"Дубай"),L"Arabian Standard Time"},
    {ru(L"Дели"),L"India Standard Time"},{ru(L"Бангкок"),L"SE Asia Standard Time"},{ru(L"Пекин"),L"China Standard Time"},
    {ru(L"Сеул"),L"Korea Standard Time"},{ru(L"Токио"),L"Tokyo Standard Time"},{ru(L"Сидней"),L"AUS Eastern Standard Time"},
    {ru(L"Нью-Йорк"),L"Eastern Standard Time"},{ru(L"Чикаго"),L"Central Standard Time"},{ru(L"Лос-Анджелес"),L"Pacific Standard Time"},
    {ru(L"Сан-Паулу"),L"E. South America Standard Time"}};
constexpr int count=int(size(cities));
static SYSTEMTIME local(const City& z,const SYSTEMTIME& utc){
    static map<const wchar_t*,TIME_ZONE_INFORMATION> known;
    auto [it,fresh]=known.try_emplace(z.key);
    if(fresh){
        struct {LONG bias,standard,daylight;SYSTEMTIME winter,summer;} r{};DWORD n=sizeof(r);
        RegGetValueW(HKEY_LOCAL_MACHINE,(L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Time Zones\\"+wstring(z.key)).c_str(),
            L"TZI",RRF_RT_REG_BINARY,nullptr,&r,&n);
        auto& i=it->second;i.Bias=r.bias;i.StandardBias=r.standard;i.DaylightBias=r.daylight;i.StandardDate=r.winter;i.DaylightDate=r.summer;
    }
    SYSTEMTIME out=utc;SystemTimeToTzSpecificLocalTime(&it->second,&utc,&out);return out;
}
static wstring clock(const City& z,const SYSTEMTIME& utc){auto t=local(z,utc);return two(t.wHour)+L":"+two(t.wMinute);}
static int minutes(const SYSTEMTIME& a,const SYSTEMTIME& b){
    FILETIME x,y;SystemTimeToFileTime(&a,&x);SystemTimeToFileTime(&b,&y);
    auto num=[](FILETIME f){return LONGLONG(f.dwHighDateTime)<<32|f.dwLowDateTime;};
    return int((num(x)-num(y))/600000000);
}
static wstring difference(const City& z,const SYSTEMTIME& utc){
    SYSTEMTIME there=local(z,utc),here=utc;SystemTimeToTzSpecificLocalTime(nullptr,&utc,&here);
    int d=minutes(there,here);
    if(!d)return ru(L"как здесь");
    wstring s=(d<0?L"−":L"+")+to_wstring(abs(d)/60)+(d%60?L":"+two(abs(d)%60):L"")+ru(L" ч");
    return there.wDay==here.wDay?s:(d>0?ru(L"завтра, "):ru(L"вчера, "))+s;
}
}
struct KeyWatch {
    HWND window=nullptr;
    HKL layout=nullptr;
    int caps=-1;
    static wstring language(HKL h){
        wchar_t tag[LOCALE_NAME_MAX_LENGTH]{},name[80]{};
        if(!LCIDToLocaleName(LOWORD(h),tag,LOCALE_NAME_MAX_LENGTH,0)||!GetLocaleInfoEx(tag,LOCALE_SNATIVELANGUAGENAME,name,80))return L"";
        CharUpperBuffW(name,1);return name;
    }
    // Returns what to say, or nothing. A window with its own language is not a change of the language.
    wstring update(HWND front,HKL now,bool on){
        wstring say;
        if(front==window&&layout&&now&&now!=layout)say=language(now);
        if(caps>=0&&caps!=int(on))say=on?ru(L"Caps Lock включён"):ru(L"Caps Lock выключен");
        window=front;layout=now;caps=on;return say;
    }
};
static KeyWatch keyWatch;
