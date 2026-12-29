#pragma once
#include <winhttp.h>
#include <thread>
#include "transport.h"
#include <ctime>
#include <optional>
#include <mutex>
#include <atomic>
#include <utility>

namespace meteo {
struct Http {
    HINTERNET h;
    ~Http(){if(h)WinHttpCloseHandle(h);}
};
static string query(const wchar_t* host,const wstring& path){
    Http session{WinHttpOpen((wstring(L"MacDesktop/")+version).c_str(),WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,nullptr,nullptr,0)};
    if(!session.h)return {};
    WinHttpSetTimeouts(session.h,4000,4500,5000,6000);
    Http server{WinHttpConnect(session.h,host,INTERNET_DEFAULT_HTTPS_PORT,0)};
    if(!server.h)return {};
    Http call{WinHttpOpenRequest(server.h,L"GET",path.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE)};
    if(!call.h)return {};
    DWORD noRedirect=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(call.h,WINHTTP_OPTION_REDIRECT_POLICY,&noRedirect,sizeof(noRedirect));
    if(!WinHttpSendRequest(call.h,nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponse(call.h,nullptr))return {};
    DWORD status=0,size=sizeof(status);
    if(!WinHttpQueryHeaders(call.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&size,nullptr)||status!=200)return {};
    string data;
    char buf[4096];DWORD n=0;
    while(WinHttpReadData(call.h,buf,sizeof(buf),&n)&&n){
        if(data.size()+n>65536)return {};
        data.append(buf,n);
    }
    return data;
}
// The value of a key, or the item with this index when the value is an array.
static optional<double> number(const string& s,const char* key,size_t pos=0,int index=0){
    pos=s.find(string("\"")+key+"\"",pos);
    if(pos==string::npos||(pos=s.find(':',pos))==string::npos)return {};
    pos=s.find_first_not_of(" [",pos+1);
    size_t close=s.find(']',pos);
    for(;index>0&&pos!=string::npos;index--){
        pos=s.find(',',pos);
        if(pos==string::npos||pos>close)return {};
        pos++;
    }
    if(pos==string::npos)return {};
    auto begin=s.c_str()+pos;char* end;
    double value=strtod(begin,&end);
    if(end==begin||!isfinite(value))return {};
    return value;
}
static wstring label(const string& s,const char* key){
    size_t pos=s.find(string("\"")+key+"\":\"");
    if(pos==string::npos)return {};
    pos+=strlen(key)+4;
    string raw=s.substr(pos,min<size_t>(s.find('"',pos)-pos,120));
    wchar_t out[128]{};MultiByteToWideChar(CP_UTF8,0,raw.c_str(),-1,out,127);
    return out;
}
struct Place { wstring name,region; double lat=0,lon=0; };
struct Day { int code=-1,high=0,low=0; };
struct Result {
    wstring city; int degree=0,code=-1; time_t at=0;
    bool night=false,missing=false;
    double lat=0,lon=0;bool known=false;
    Day days[5];
    struct Hour { int code=-1,hour=0,degree=0; } hours[8];
};
static Result current;
static Result pending;
static mutex weatherLock;
static wstring city;
static double cityLat=0,cityLon=0;
static bool known=false; // the coordinates are set, no search by name is needed
static bool here=false;  // the place comes from Windows and is checked again at each start
static bool busy=false,failed=false;
static time_t last=0;
static wstring config(){return root+L"\\weather.dat";}
static void save(){
    auto path=config();
    if(city.empty()){DeleteFileW(path.c_str());screen::tell(screen::Weather);return;}
    if(auto f=_wfopen(path.c_str(),L"wt, ccs=UTF-8")){
        fwprintf(f,L"%ls\n%lld %lld %d %d\n",city.c_str(),(long long)last,(long long)current.at,current.degree,current.code);
        fwprintf(f,L"%lf %lf %d %d\n",cityLat,cityLon,int(known),int(here));
        fclose(f);screen::tell(screen::Weather);
    }
}
static void load(){
    if(auto f=_wfopen(config().c_str(),L"rt, ccs=UTF-8")){
        wchar_t buf[85]={};long long a=0,b=0;int temp=0,code=0,k=0,h=0;double lat=0,lon=0;
        if(fgetws(buf,85,f)&&fwscanf(f,L"%lld %lld %d %d",&a,&b,&temp,&code)==4&&
           temp>=-100&&temp<=100&&code>=-1&&code<=100&&a>=0&&a<=time(nullptr)+60&&b>=0&&b<=a+60){
            buf[wcscspn(buf,L"\r\n")]=0;
            // A reading that is hours old must not look like the weather now.
            city=buf;current={city,temp,time(nullptr)-b>6*3600?-1:code,b};
            // The forecast is not stored, so the first request goes out at once.
            last=0;
            if(fwscanf(f,L"%lf %lf %d %d",&lat,&lon,&k,&h)==4&&abs(lat)<=90&&abs(lon)<=180){
                cityLat=lat;cityLon=lon;known=k==1;here=known&&h==1;
            }
        }
        fclose(f);
    }
}
static vector<Place> places(const string& data){
    vector<Place> out;
    for(size_t at=data.find("{\"id\":");at!=string::npos&&out.size()<5;){
        size_t next=data.find("{\"id\":",at+1);
        string one=data.substr(at,next==string::npos?next:next-at);at=next;
        auto lat=number(one,"latitude"),lon=number(one,"longitude");
        Place p{label(one,"name"),label(one,"admin1")};
        auto country=label(one,"country");
        if(!country.empty())p.region+=(p.region.empty()?L"":L", ")+country;
        if(p.name.empty()||!lat||!lon||abs(*lat)>90||abs(*lon)>180)continue;
        p.lat=*lat;p.lon=*lon;out.push_back(p);
    }
    return out;
}
static vector<Place> geocode(const wstring& name,bool* answered=nullptr){
    char utf[512]{};WideCharToMultiByte(CP_UTF8,0,name.c_str(),-1,utf,511,nullptr,nullptr);
    wstring encoded;
    for(unsigned char ch:string(utf)){wchar_t s[5];swprintf(s,5,L"%%%02X",ch);encoded+=s;}
    auto data=query(L"geocoding-api.open-meteo.com",L"/v1/search?name="+encoded+L"&count=5&language="+wstring(langCodes[language()]));
    if(answered)*answered=!data.empty();
    return places(data);
}
static bool parse(const string& data,Result& result){
    size_t now=data.find("\"current\":"),daily=data.find("\"daily\":"),hourly=data.find("\"hourly\":");
    if(now==string::npos)return false;
    auto temp=number(data,"temperature_2m",now),code=number(data,"weather_code",now),day=number(data,"is_day",now);
    if(!temp||!code||abs(*temp)>100||*code<0||*code>100)return false;
    result.degree=lround(*temp);result.code=lround(*code);result.night=day&&*day==0;result.at=time(nullptr);
    if(daily!=string::npos)for(int i=0;i<5;i++){
        auto c=number(data,"weather_code",daily,i),h=number(data,"temperature_2m_max",daily,i),l=number(data,"temperature_2m_min",daily,i);
        if(c&&h&&l&&abs(*h)<=100&&abs(*l)<=100)result.days[i]={int(lround(*c)),int(lround(*h)),int(lround(*l))};
    }
    if(hourly!=string::npos){
        size_t clock=data.find("\"time\":[\"",hourly);
        int first=clock!=string::npos&&clock+22<=data.size()&&data[clock+19]=='T'?atoi(data.substr(clock+20,2).c_str()):-1;
        if(first>=0&&first<24)for(int i=0;i<8;i++){
            auto c=number(data,"weather_code",hourly,i),t=number(data,"temperature_2m",hourly,i);
            if(c&&t&&abs(*t)<=100)result.hours[i]={int(lround(*c)),(first+i)%24,int(lround(*t))};
        }
    }
    return true;
}
static Result lookup(Result result){
    if(!result.known){
        bool answered=false;
        auto found=geocode(result.city,&answered);
        if(found.empty()){result.missing=answered;return result;}
        result.lat=found[0].lat;result.lon=found[0].lon;result.known=true;
    }
    parse(query(L"api.open-meteo.com",L"/v1/forecast?latitude="+to_wstring(result.lat)+L"&longitude="+to_wstring(result.lon)+
        L"&current=temperature_2m,weather_code,is_day&daily=weather_code,temperature_2m_max,temperature_2m_min"
        L"&hourly=temperature_2m,weather_code&forecast_hours=8&timezone=auto&forecast_days=5"),result);
    return result;
}
static void update(HWND target){
    if(screen::second||city.empty()||busy||time(nullptr)-last<1800)return; // the main process asks for all monitors
    busy=true;last=time(nullptr);save();
    Result request{city};request.lat=cityLat;request.lon=cityLon;request.known=known;
    thread([target,request]{
        auto data=lookup(request);
        lock_guard guard(weatherLock);
        pending=move(data);
        PostMessageW(target,WM_APP+7,0,0);
    }).detach();
}
static void receive(){
    lock_guard guard(weatherLock);
    if(pending.city.empty())return;
    Result result=exchange(pending,Result{});
    busy=false;
    if(result.city!=city||(known&&(result.lat!=cityLat||result.lon!=cityLon)))return;
    failed=result.code<0;
    if(!failed){current=result;cityLat=result.lat;cityLon=result.lon;known=true;}
    else{
        current.missing=result.missing;
        last=time(nullptr)-(result.missing?0:1500); // no connection: try again in five minutes
    }
    save();
}
static void change(const Place& p,bool fromWindows,HWND target){
    city=p.name;cityLat=p.lat;cityLon=p.lon;known=!city.empty();here=fromWindows;
    current={city};last=0;failed=false;save();update(target);
}
// Results of the threads below. The numbers drop answers to questions already replaced.
static vector<Place> found,foundPending;
static bool similar=false,similarPending=false,searching=false,chooseFirst=false;
static atomic<int> searchTurn=0;
static wstring searched;
static void find(const wstring& name,bool first,HWND target){
    chooseFirst=first;
    if(name==searched&&(searching||!found.empty())){if(!searching)PostMessageW(target,WM_APP+37,searchTurn,1);return;}
    searched=name;searching=true;
    thread([target,name,turn=++searchTurn]{
        auto list=geocode(name);bool close=false;
        // The service does not forgive typing errors. Offer names with the same beginning.
        wstring part=name;
        while(list.empty()&&part.size()>4&&name.size()-part.size()<5){part.pop_back();list=geocode(part);close=true;}
        {lock_guard guard(weatherLock);if(turn!=searchTurn)return;foundPending=move(list);similarPending=close;}
        PostMessageW(target,WM_APP+37,turn,0);
    }).detach();
}
static void forget(){++searchTurn;searching=chooseFirst=false;found.clear();searched.clear();}
// True when the first place should be taken at once.
static bool receiveSearch(int turn,bool ready){
    if(turn!=searchTurn)return false;
    if(!ready){lock_guard guard(weatherLock);found=move(foundPending);foundPending.clear();similar=similarPending;searching=false;}
    return exchange(chooseFirst,false)&&!found.empty()&&!similar;
}
static bool locating=false,spotWanted=false;
static bool asking=false; // Windows did not tell the place, so the page asks for the city
static Place spotPending;
static void locate(HWND target){
    spotWanted=true;
    if(locating)return;
    locating=true;
    thread([target]{
        Place p{ru(L"Моё место")};bool ok=transport::position(p.lat,p.lon);
        // About one kilometre is enough for the weather, so nothing finer leaves the PC.
        p.lat=round(p.lat*100)/100;p.lon=round(p.lon*100)/100;
        {lock_guard guard(weatherLock);spotPending=p;}
        PostMessageW(target,WM_APP+36,ok,0);
    }).detach();
}
static const wchar_t* words(int k){
    return k==0?ru(L"Ясно"):k<=2?ru(L"Малооблачно"):k==3?ru(L"Облачно"):k<=48?ru(L"Туман"):
        k<=57?ru(L"Морось"):k<=67?ru(L"Дождь"):k<=77?ru(L"Снег"):k<=82?ru(L"Ливень"):k<=86?ru(L"Снегопад"):ru(L"Гроза");
}
static const wchar_t* trouble(){
    return busy||locating?ru(L"Обновление…"):current.missing?ru(L"Город не найден"):ru(L"Нет связи");
}
// The sun, moon or cloud itself, about 60 units wide around x and y.
static void sign(Canvas& c,float x,float y,int code,bool night){
    const bool clouds=code<0||code>0,fog=code==45||code==48,storm=code>=95;
    const bool snow=(code>=71&&code<=77)||code==85||code==86;
    const bool rain=code>48&&!snow&&!storm,clear=code>=0&&code<3;
    if(clear){
        float sx=x+(clouds?9:0),sy=y-(clouds?10:0);
        c.glow(sx,sy,49,49,night?0xd6efff:0xffdc85,.8f);
        if(night)c.path({sx,sy-18},[&](auto s){
            s->AddBezier({{sx-27,sy-13},{sx-13,sy+28},{sx+10,sy+15}});
            s->AddLine({sx+17,sy+6});
            s->AddBezier({{sx+1,sy+12},{sx-8,sy-6},{sx,sy-18}});
        },0xfffbe0);
        else c.dot(sx,sy,18,0xffefac);
    }
    if(clouds){
        c.dot(x-13,y+6,12,0xe5efff);c.dot(x-1,y,16,0xf9fcff);
        c.dot(x+14,y+7,11,0xd8e9ff);c.box({x-15,y+5,32,13},6,0xe7f1ff);
        if(fog)for(int j=0;j<2;j++)c.line(x-18+j*5,y+24+j*6,x+19-j*6,y+24+j*6,2,white,.8);
        if(storm)c.poly({{x-1,y+11},{x-10,y+27},{x-2,y+27},{x-7,y+40},{x+11,y+21},{x+3,y+21},{x+8,y+11}},0xffce4d);
        if(snow||rain)for(int j=0;j<3;j++){
            float dx=x-13+j*12,dy=y+24+(j%2)*5;
            if(snow)c.dot(dx,dy,2,white);
            else c.line(dx,dy,dx-2,dy+6,2,0x94e2ff);
        }
    }
}
static void sky(Canvas& c,Box b,float x,float y,int code,bool night){
    const bool snow=(code>=71&&code<=77)||code==85||code==86,clear=code>=0&&code<3;
    c.clipped(b,24,[&]{
        Color a=night?0x111635:clear?0x165aaf:snow?0x476a97:0x303951;
        Color z=night?0x364179:clear?0x51bcf5:snow?0x83afcf:0x708caf;
        c.grad(b,0,a,z,1,1,true);
        c.glow(x,y+35,96,84,code>=95?0x9683ff:0x86dbff,.28f);
        if(night){
            for(int j=0;j<18;j++)c.dot(x-90+(j*47)%149,y-53+(j*29)%100,j%3?.65f:1,white,.45f);
        }
        sign(c,x,y,code,night);
    });
}
static void paint(Canvas& c){
    int k=current.code;
    sky(c,{0,0,180,180},134,70,k,k<0?today.wHour<6||today.wHour>=20:current.night);
    c.text(city,{17,9,146,30},16,white,600);
    if(k<0){
        c.text(L"—°",{16,30,90,65},45,white,350);
        c.text(trouble(),{18,112,150,27},15,white,600);
        c.text(busy||locating?L"Open-Meteo":ru(L"Нажмите, чтобы выбрать"),{18,141,154,22},11,white,400,0,.8);return;
    }
    c.text(to_wstring(current.degree)+L"°",{16,35,92,64},current.degree<=-10?36:43,white,400);
    c.text(words(k),{18,106,150,26},15,white,600);
    c.line(18,136,161,136,1,white,.18f);
    if(current.days[0].code>=0)
        c.text(L"↑"+to_wstring(current.days[0].high)+L"°  ↓"+to_wstring(current.days[0].low)+L"°",{18,140,90,24},13,white,600);
    c.text(L"Open-Meteo",{96,140,66,24},10,white,400,2,.7);
}
// The large card of the weather page: now on the left, five days on the right.
static void forecast(Canvas& c,Box b){
    int k=current.code;
    sky(c,b,b.x+66,b.y+62,k,k<0?today.wHour<6||today.wHour>=20:current.night);
    c.text(city,{b.x+128,b.y+18,b.w-150,32},19,white,650);
    if(k<0){c.text(trouble(),{b.x+128,b.y+52,b.w-150,40},17,white,500);return;}
    c.text(to_wstring(current.degree)+L"°",{b.x+128,b.y+48,130,58},46,white,450);
    tm stamp{};localtime_s(&stamp,&current.at);
    c.text(words(k),{b.x+240,b.y+52,b.w-260,28},16,white,600);
    c.text(ru(L"Обновлено в ")+two(stamp.tm_hour)+L":"+two(stamp.tm_min),{b.x+240,b.y+76,b.w-260,24},12.5f,white,450,0,.8f);
    if(current.days[0].code<0)return;
    c.line(b.x+20,b.y+118,b.x+b.w-20,b.y+118,1,white,.2f);
    float step=(b.w-24)/5;
    for(int i=0;i<5&&current.days[i].code>=0;i++){
        auto& d=current.days[i];float x=b.x+12+i*step;
        {Transform tr(c,at(x+step/2,b.y+163,.62f));sign(c,0,0,d.code,false);}
        c.text(i?days[(today.wDayOfWeek+i)%7]:ru(L"Сегодня"),{x,b.y+123,step,22},13,white,600,1,i?.85f:1);
        c.text(to_wstring(d.high)+L"°",{x,b.y+190,step/2-3,24},14.5f,white,650,2);
        c.text(to_wstring(d.low)+L"°",{x+step/2+3,b.y+190,step/2,24},14.5f,white,500,0,.65f);
    }
}
}
