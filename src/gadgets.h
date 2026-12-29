#pragma once
#include "planner.h"
// The widgets added in 0.16. Each draws one card of 180 units or a wide one of 378.
// What they show is collected in "gadgets" by the running program.
namespace rates {
// The only use of the internet besides the weather, and only when the user has switched it on.
static map<string,double> perDollar;
static mutex guard;
static string pending;
static bool busy=false,failed=false;
static time_t asked=0;
static bool allowed(){return prefs.on[MoneyNet]||prefs.widgetOn[MoneyW];}
static void update(HWND target){
    if(!allowed()||busy||time(nullptr)-asked<(failed?600:6*3600))return;
    busy=true;asked=time(nullptr);
    try{thread([target]{
        auto data=meteo::query(L"open.er-api.com",L"/v6/latest/USD");
        {lock_guard lock(guard);pending=move(data);}
        PostMessageW(target,WM_APP+42,0,0);
    }).detach();}catch(const system_error&){busy=false;}
}
static bool parse(const string& data){
    size_t at=data.find("\"rates\":{");if(at==string::npos)return false;
    map<string,double> fresh;
    for(at=data.find('"',at+8);at!=string::npos&&fresh.size()<400;at=data.find('"',at)){
        if(at+6>data.size()||data[at+4]!='"'||data[at+5]!=':')break;
        double v=strtod(data.c_str()+at+6,nullptr);
        if(isfinite(v)&&v>0)fresh[data.substr(at+1,3)]=v;
        at+=6;
    }
    if(!fresh.count("EUR"))return false;
    perDollar=move(fresh);return true;
}
static void receive(){string data;{lock_guard lock(guard);data=exchange(pending,"");}busy=false;failed=!parse(data);}
static double convert(double sum,const string& from,const string& to){
    auto a=perDollar.find(from),b=perDollar.find(to);
    return a==perDollar.end()||b==perDollar.end()?NAN:sum/a->second*b->second;
}
static string home(){
    static string code=[]{wchar_t s[10]{};GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT,LOCALE_SINTLSYMBOL,s,10);
        string out;for(auto p=s;*p&&out.size()<3;p++)out+=char(*p);return out;}();
    return code;
}
static string target(){return prefs.moneyTo?moneyCodes[prefs.moneyTo-1]:home();}
constexpr size_t rows=3; // the card has room for three
// What the card shows, as numbers in the list of codes.
static vector<int> chosen(){
    vector<int> out;const string to=target();
    for(int i=0;i<int(size(moneyCodes))&&out.size()<rows;i++)if((prefs.money?prefs.money>>i&1:i<4)&&moneyCodes[i]!=to)out.push_back(i);
    return out;
}
// Adds a currency or takes it away. The first one makes room when there are three already, the last one stays.
static void choose(int i){
    auto now=chosen();int bits=0;const auto at=find(now.begin(),now.end(),i);
    if(at!=now.end()){if(now.size()>1)now.erase(at);}
    else{if(now.size()>=rows)now.erase(now.begin());now.push_back(i);}
    for(int j:now)bits|=1<<j;
    prefs.money=bits;
}
}
// Minutes after midnight in the time zone of the computer. False where the sun does not rise or set.
static bool sunTimes(double lat,double lon,int year,int month,int day,int zone,int& rise,int& set){
    int n=day;for(int m=1;m<month;m++)n+=monthDays(year,m);
    const double rad=acos(-1)/180,g=2*180*rad/365*(n-1);
    double shift=229.18*(.000075+.001868*cos(g)-.032077*sin(g)-.014615*cos(2*g)-.040849*sin(2*g));
    double tilt=.006918-.399912*cos(g)+.070257*sin(g)-.006758*cos(2*g)+.000907*sin(2*g)-.002697*cos(3*g)+.00148*sin(3*g);
    double c=cos(90.833*rad)/(cos(lat*rad)*cos(tilt))-tan(lat*rad)*tan(tilt);
    if(!(abs(c)<1))return false;
    double half=acos(c)/rad*4,noon=720-4*lon-shift+zone;
    auto wrap=[](double m){return (int(lround(m))%1440+1440)%1440;};
    rise=wrap(noon-half);set=wrap(noon+half);return true;
}
static int zoneMinutes(){
    SYSTEMTIME utc,here;GetSystemTime(&utc);SystemTimeToTzSpecificLocalTime(nullptr,&utc,&here);return zones::minutes(here,utc);
}
// Sunrise and sunset of today, or false while the place is unknown.
static bool sunToday(int& rise,int& set){
    return meteo::known&&sunTimes(meteo::cityLat,meteo::cityLon,today.wYear,today.wMonth,today.wDay,zoneMinutes(),rise,set)&&rise+60<set;
}
// The light was drawn for a sunrise at 6:45 and a sunset at 19:30. The real day is stretched onto it.
static int sunLight(int minute){
    int rise=0,set=0;if(!sunToday(rise,set))return minute;
    if(minute<rise)return minute*405/max(1,rise);
    if(minute<set)return 405+(minute-rise)*765/(set-rise);
    return min(1439,1170+(minute-set)*270/max(1,1440-set));
}
struct Gadgets {
    struct Disk {wstring name;double used=0;wstring free;};
    enum Id {AddTodo=100,Previous=201,Toggle,Next};
    wstring noteTitle,noteText;
    vector<Disk> disks;
    int gpu=-1;
    const Track* song=nullptr;
    shared_ptr<vector<BYTE>> art;   // the cover that is already in the picture below
    Picture cover;
    vector<pair<Box,int>> areas[WidgetKinds];
    // The marks of all fixed drives, for the menu.
    static vector<wstring> drives(){
        vector<wstring> out;wchar_t all[256]{};GetLogicalDriveStringsW(255,all);
        for(auto p=all;*p;p+=wcslen(p)+1)if(GetDriveTypeW(p)==DRIVE_FIXED)out.push_back(p);
        return out;
    }
    static bool wantsDisk(const wchar_t* p){return !prefs.disks||prefs.disks>>((*p|32)-L'a')&1;}
    void readDisks(){
        disks.clear();wchar_t all[256]{};GetLogicalDriveStringsW(255,all);
        for(auto p=all;*p&&disks.size()<4;p+=wcslen(p)+1){
            ULARGE_INTEGER room{},size{};
            if(GetDriveTypeW(p)!=DRIVE_FIXED||!wantsDisk(p)||!GetDiskFreeSpaceExW(p,&room,&size,nullptr)||!size.QuadPart)continue;
            disks.push_back({wstring(p,2),1-double(room.QuadPart)/size.QuadPart,to_wstring(room.QuadPart>>30)+ru(L" ГБ")});
        }
    }
    int hit(int kind,float x,float y)const{
        for(auto& [b,id]:areas[kind])if(b.has(x,y))return id;
        return -1;
    }
};
static Gadgets gadgets;

static bool batteryHere(){SYSTEM_POWER_STATUS s{};return GetSystemPowerStatus(&s)&&s.BatteryFlag!=128&&s.BatteryLifePercent<=100;}
static bool widgetReady(int i){return prefs.widgetOn[i]&&(i!=BatteryW||batteryHere());}
// Several widgets on one place: only one of them is seen, the wheel turns them over.
static bool inStack(int i){return prefs.on[StackCards]&&prefs.stack>>i&1&&widgetReady(i);}
static int stackStep(int from,int dir){
    for(int n=1;n<=WidgetKinds;n++){int j=((from+dir*n)%WidgetKinds+WidgetKinds)%WidgetKinds;if(inStack(j))return j;}
    return -1;
}
static int stackTop(){return inStack(prefs.stackTop)?prefs.stackTop:stackStep(-1,1);}
static bool widgetShown(int i){return widgetReady(i)&&(!inStack(i)||i==stackTop());}
static void paragraph(Canvas& c,const wstring& s,Box b,float size,Color color,int weight=400,float alpha=1){
    IDWriteTextFormat* f=nullptr;IDWriteTextLayout* l=nullptr;IDWriteInlineObject* dots=nullptr;DWRITE_TEXT_METRICS m{};
    if(language()!=Ru&&size>10&&translated(s)&&SUCCEEDED(fonts->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT(weight),DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,size,localeName(),&f))&&SUCCEEDED(fonts->CreateTextLayout(s.c_str(),UINT32(s.size()),f,b.w,b.h,&l))){
        l->GetMetrics(&m);drop(l);drop(f);if(m.height>b.h){paragraph(c,s,b,size-.5f,color,weight,alpha);return;}
    }
    if(SUCCEEDED(fonts->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT(weight),DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,size,localeName(),&f))){
        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_WORD,0,0};
        if(SUCCEEDED(fonts->CreateEllipsisTrimmingSign(f,&dots)))f->SetTrimming(&trim,dots);
        if(SUCCEEDED(fonts->CreateTextLayout(s.c_str(),UINT32(s.size()),f,b.w,b.h,&l)))
            c.rt->DrawTextLayout({b.x,b.y},l,c.color(color,alpha),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    drop(l);drop(dots);drop(f);
}
static bool handClock(){return prefs.clockFace==0||prefs.clockFace==3;}
static wstring roman(int n){
    static constexpr pair<int,const wchar_t*> parts[]={{50,L"L"},{40,L"XL"},{10,L"X"},{9,L"IX"},{5,L"V"},{4,L"IV"},{1,L"I"}};
    wstring s;for(auto [v,t]:parts)for(;n>=v;n-=v)s+=t;return s;
}
// The clock of the desktop in one of five looks.
static void clockFace(Canvas& c,int face){
    const bool dark=prefs.dark;const Color fg=dark?white:ink,soft=dark?0xb9bdcb:0x6a7082;
    const int hour=today.wHour,minute=today.wMinute;constexpr float turn=6.2831853f;
    auto fitted=[&](const wstring& s,Box b,float size,Color color,int weight,const wchar_t* family=L"Segoe UI"){
        if(float w=Canvas::textWidth(s,size,weight,family);w>b.w-4)size*=(b.w-4)/w;
        c.text(s,b,size,color,weight,1,1,family);
    };
    if(face==1){
        // Only the figures, so a soft shadow keeps them readable on any picture.
        auto s=two(hour)+L":"+two(minute);
        for(int j=1;j<=4;j++)c.text(s,{-10,44.f+j,200,92},66,0,600,1,.11f);
        c.text(s,{-10,44,200,92},66,white,600,1);return;
    }
    if(face==2||face==4){
        c.grad({0,0,180,180},29,dark?0x373945:white,dark?0x1c1e28:0xf0f3fa,.99,.98,true);
        if(face==2){
            fitted(to_wstring((hour+11)%12+1)+L":"+two(minute),{8,38,164,76},58,fg,600);
            c.text(hour<12?L"AM":L"PM",{8,112,164,30},20,0xff9500,700,1);
        }else{
            // The Romans had no zero: midnight is the 24th hour, and a full hour has no minutes.
            fitted(roman(hour?hour:24),{8,minute?26.f:52.f,164,72},52,fg,600,L"Georgia");
            if(minute){c.line(66,98,114,98,1.5f,0xff9500);fitted(roman(minute),{8,102,164,50},32,soft,600,L"Georgia");}
        }
        return;
    }
    c.grad({0,0,180,180},29,dark?0x1b1c24:0x23242c,dark?0x0c0d12:0x101116,1,1,true);
    const Color plate=dark?0x2a2c37:white,mark=dark?white:0x15161c;
    c.dot(90,90,79,plate);c.dot(90,90,79,0,.16f,1);
    auto spot=[&](float part,float r){return Point{90+r*sinf(part*turn),90-r*cosf(part*turn)};};
    for(int i=0;i<60;i++){
        const bool big=i%5==0;auto a=spot(i/60.f,big?70:73),b=spot(i/60.f,76);
        c.line(a.x,a.y,b.x,b.y,big?2.f:1.f,mark,big?.9f:.35f);
    }
    for(int i=1;i<=12;i++){
        auto p=spot(i/12.f,face==3?56:58);const auto s=face==3?roman(i):to_wstring(i);
        c.text(s,{p.x-18,p.y-13,36,25},face==3?14.f:16.f,mark,face==3?700:600,1,1,face==3?L"Georgia":L"Segoe UI");
    }
    auto hand=[&](float part,float length,float back,float width,Color color){
        auto a=spot(part,length),b=spot(part,-back);c.line(b.x,b.y,a.x,a.y,width,color);
    };
    hand((hour%12+minute/60.f)/12,40,9,5.5f,mark);hand((minute+today.wSecond/60.f)/60,60,11,3.8f,mark);
    hand(today.wSecond/60.f,66,16,1.6f,0xff9500);c.dot(90,90,4.5f,0xff9500);c.dot(90,90,1.7f,plate);
}
static void gadget(Canvas& c,int kind){
    const bool dark=prefs.dark;
    const Color fg=dark?white:ink,soft=dark?0xb9bdcb:0x6a7082;
    const float w=widgetWide[kind]?378:180;
    auto& areas=gadgets.areas[kind];areas.clear();
    auto card=[&]{c.grad({0,0,w,180},29,dark?0x373945:white,dark?0x1c1e28:0xf0f3fa,.99,.98,true);};
    auto title=[&](const wstring& s,Color tone){c.text(s,{18,12,w-36,25},13,tone,650);};
    auto bar=[&](float x,float y,float len,double part,Color tone){
        c.box({x,y,len,7},3.5f,fg,.14f);part=clamp(part,0.,1.);
        if(part>0)c.box({x,y,max(7.f,float(len*part)),7},3.5f,tone);
    };
    Moment now=Moment::of(today);
    switch(kind){
    case NoteW:
        c.grad({0,0,w,180},29,dark?0x4a4022:0xfff6cf,dark?0x2c2616:0xffe99a,1,1,true);
        c.text(ru(L"Заметка"),{18,12,120,25},13,dark?0xffd76a:0xa87400,650);
        if(gadgets.noteTitle.empty()&&gadgets.noteText.empty())paragraph(c,ru(L"Здесь появится последняя заметка. Нажмите, чтобы написать."),{18,42,146,120},14,fg,450,.75f);
        else{
            c.text(gadgets.noteTitle,{18,38,146,28},16,fg,650);
            paragraph(c,gadgets.noteText,{18,68,146,96},13,fg,450,.85f);
        }
        break;
    case TodoW:{
        card();int n=planner.left();
        title(n?ru(L"Дела   ")+to_wstring(n):ru(L"Дела"),0xff9500);
        c.dot(153,25,12,fg,.09f);c.sym(0xe710,{141,13,24,24},11,fg);areas.push_back({{132,4,44,40},Gadgets::AddTodo});
        if(planner.todos.empty())paragraph(c,ru(L"Пока ничего. Нажмите «+», чтобы добавить."),{18,46,146,80},13.5f,soft,450);
        // Undone first. Five rows fit.
        float y=42;
        for(int done=0;done<2;done++)for(int i=0;i<int(planner.todos.size())&&y<164;i++){
            auto& t=planner.todos[i];if(t.done!=bool(done))continue;
            if(t.done){c.dot(27,y+12,8,0xff9500);c.sym(0xe73e,{17,y+2,20,20},9,white);}
            else c.ellipse(27,y+12,7.5f,7.5f,soft,.9f,1.5f);
            c.text(t.text,{42,y,124,24},13,t.done?soft:fg,500);
            if(t.done)c.line(42,y+13,42+min(124.f,Canvas::textWidth(t.text,13,500)),y+13,1,soft);
            areas.push_back({{8,y,164,24},i});y+=25;
        }
        break;}
    case BatteryW:{
        card();SYSTEM_POWER_STATUS s{};
        bool any=GetSystemPowerStatus(&s)&&s.BatteryFlag!=128&&s.BatteryLifePercent<=100;int p=any?s.BatteryLifePercent:0;
        Color tone=s.ACLineStatus==1?0x34c759:p<=20?0xff453a:0x34c759;
        c.ring(90,80,50,1,8,fg,.12f);c.ring(90,80,50,p/100.f,8,tone);
        c.sym(s.ACLineStatus==1?0xe945:0xe850,{66,56,48,48},26,fg);
        c.text(any?to_wstring(p)+L" %":ru(L"Батареи нет"),{10,138,160,30},any?20:14,fg,650,1);
        break;}
    case LoadW:{
        card();title(ru(L"Компьютер"),0x0a84ff);
        int v[]={load.cpu,load.ram,gadgets.gpu};
        for(int i=0,n=0;i<3;i++)if(prefs.loadRows>>i&1){
            float y=42+n++*43;c.text(loadNames[i],{18,y,100,22},13,fg,500);
            c.text(v[i]<0?L"—":to_wstring(v[i])+L" %",{100,y,62,22},13,fg,650,2);
            bar(18,y+25,144,v[i]/100.,v[i]>=88?0xff9500:i==0?0x0a84ff:i==1?0xaf52de:0x34c759);
        }
        break;}
    case DiskW:{
        card();title(ru(L"Свободно"),0x8e8e93);
        float y=42;
        for(size_t i=0;i<gadgets.disks.size()&&i<3;i++,y+=43){
            auto& d=gadgets.disks[i];c.text(d.name,{18,y,40,22},14,fg,650);
            c.text(d.free,{60,y,102,22},13,fg,500,2);bar(18,y+25,144,d.used,d.used>.9?0xff453a:0x0a84ff);
        }
        break;}
    case HoursW:{
        auto& r=meteo::current;bool any=r.code>=0&&r.hours[0].code>=0;
        meteo::sky(c,{0,0,378,180},700,70,r.code,r.night);
        c.text(meteo::city.empty()?ru(L"Погода по часам"):meteo::city,{18,10,200,28},15,white,650);
        if(any)c.text(to_wstring(r.degree)+L"°   "+meteo::words(r.code),{180,10,180,28},14,white,550,2);
        else{c.text(meteo::city.empty()?ru(L"Нажмите, чтобы выбрать город"):meteo::trouble(),{18,70,340,40},16,white,500,1);break;}
        c.line(18,44,360,44,1,white,.2f);
        for(int i=0;i<8&&r.hours[i].code>=0;i++){
            auto& h=r.hours[i];float x=14+i*44.f;
            c.text(i?two(h.hour):ru(L"Сейчас"),{x-6,54,56,20},i?13:11.5f,white,600,1,i?.85f:1);
            {Transform tr(c,at(x+22,101,.56f));meteo::sign(c,0,0,h.code,h.hour<6||h.hour>=21);}
            c.text(to_wstring(h.degree)+L"°",{x-4,136,54,26},16,white,650,1);
        }
        break;}
    case CountdownW:{
        c.grad({0,0,w,180},29,0xff6a88,0x8b5cf6,1,1,true);
        auto when=planner.nextWait(now);int days=when.daysFrom(now);
        c.text(planner.waitName,{16,14,148,28},15,white,650,1);
        c.text(to_wstring(abs(days)),{6,42,168,76},abs(days)>999?48:62,white,600,1);
        c.text(!days?ru(L"Это сегодня!"):plural(days,ru(L"день"),ru(L"дня"),ru(L"дней"))+(days<0?ru(L" прошло"):L""),{16,114,148,24},15,white,600,1);
        c.text(dayMonth(when.day,when.month,when.year),{16,140,148,22},12.5f,white,500,1,.8f);
        break;}
    case WorldW:{
        c.grad({0,0,w,180},29,0x1d2140,0x0d0f22,1,1,true);
        c.text(ru(L"Мировое время"),{18,12,150,25},13,0x9db4ff,650);
        if(!prefs.zones())paragraph(c,ru(L"Нажмите и выберите города."),{18,46,146,80},14,white,450,.8f);
        SYSTEMTIME utc;GetSystemTime(&utc);float y=42;
        for(int z:prefs.zone)if(z>=0){
            auto& city=zones::cities[z];
            c.text(city.name,{18,y,92,22},13.5f,white,600);c.text(zones::difference(city,utc),{18,y+18,110,18},10.5f,white,450,0,.6f);
            c.text(zones::clock(city,utc),{96,y,68,32},19,white,600,2);y+=43;
        }
        break;}
    case PlayerW:{
        const Track none;auto& s=gadgets.song?*gadgets.song:none;bool on=s.active();
        c.grad({0,0,w,180},29,0x2b2b33,0x101014,1,1,true);
        if(on&&s.art&&s.art!=gadgets.art&&s.art->size()==128*128*4){gadgets.art=s.art;gadgets.cover={128,128,*s.art};}
        if(on&&s.art&&gadgets.cover.w)c.clipped({18,24,132,132},16,[&]{drawPicture(c,gadgets.cover,{18,24,132,132},true);});
        else{c.grad({18,24,132,132},16,0xff5e7e,0x7a2b6f,1,1,true);c.sym(0xe8d6,{18,24,132,132},46,white,.9f);}
        c.text(on?s.title:ru(L"Ничего не играет"),{168,26,194,28},17,white,650);
        c.text(on?s.artist:ru(L"Включите музыку или видео"),{168,52,194,22},13,0xb7b7c0,500);
        if(on&&s.duration>0){
            double at=s.elapsed(GetTickCount64());
            c.box({168,86,190,5},2.5f,white,.2f);c.box({168,86,float(190*clamp(at/s.duration,0.,1.)),5},2.5f,white,.9f);
        }
        const wchar_t glyphs[]={0xe892,wchar_t(on&&s.playing?0xe769:0xe768),0xe893};
        for(int i=0;i<3;i++){
            Box b{176+i*62.f,104,48,48};bool can=on&&(i==0?s.previous:i==1?s.toggle:s.next);
            if(can)areas.push_back({b,Gadgets::Previous+i});
            c.sym(glyphs[i],b,i==1?26:20,white,can?1:.35f);
        }
        break;}
    case SunW:{
        c.grad({0,0,w,180},29,0xf7a14b,0x5b4b9a,1,1,true);
        int rise=0,set=0,minute=today.wHour*60+today.wMinute;
        if(!meteo::known){paragraph(c,ru(L"Нажмите и укажите город, чтобы видеть восход и закат."),{18,40,146,110},14,white,500);break;}
        bool both=sunTimes(meteo::cityLat,meteo::cityLon,today.wYear,today.wMonth,today.wDay,zoneMinutes(),rise,set);
        if(!both){paragraph(c,ru(L"Сегодня солнце здесь не восходит или не заходит."),{18,40,146,110},14,white,500);break;}
        bool day=minute>=rise&&minute<set;
        c.text(day?ru(L"Закат"):ru(L"Восход"),{18,12,146,24},13,white,650);
        int next=day?set:rise;c.text(two(next/60)+L":"+two(next%60),{18,32,146,44},32,white,600);
        // The path of the sun over the horizon.
        for(int i=0;i<=30;i++){float p=i/30.f;c.dot(22+136*p,140-46*sinf(p*3.14159f),1.3f,white,.55f);}
        c.line(14,140,166,140,1,white,.5f);
        if(day){float p=float(minute-rise)/max(1,set-rise);c.glow(22+136*p,140-46*sinf(p*3.14159f),26,26,0xfff0a8,.9f);c.dot(22+136*p,140-46*sinf(p*3.14159f),7,0xfff4c4);}
        int other=day?rise:set;
        c.text((day?ru(L"Восход "):ru(L"Закат "))+two(other/60)+L":"+two(other%60),{18,146,146,22},12,white,550,0,.85f);
        break;}
    case ClockW:clockFace(c,prefs.clockFace);break;
    case MoneyW:{
        card();title(ru(L"Курс валют"),0x30a46c);
        const string home=rates::target();float y=42;
        for(int i:rates::chosen()){
            const string code=moneyCodes[i];
            double v=rates::convert(1,code,home);wchar_t s[40]{};
            // A cheap currency is easier to read by the hundred.
            int many=isfinite(v)&&v<.1?100:1;
            if(isfinite(v))swprintf(s,40,L"%.2f",v*many);else wcscpy(s,L"—");
            if(!dotted())for(auto p=s;*p;p++)if(*p==L'.')*p=L',';
            c.text((many>1?L"100 ":L"")+wstring(code.begin(),code.end()),{18,y,80,24},14,fg,650);
            c.text(s,{80,y,82,24},16,fg,600,2);y+=33;
        }
        c.text(ru(L"в ")+wstring(home.begin(),home.end())+(rates::perDollar.empty()?rates::busy?ru(L" • обновление…"):ru(L" • нет связи"):L""),{18,136,146,18},11,soft,500);
        c.text(L"exchangerate-api.com",{18,152,146,16},9.5f,soft,450);
        break;}
    }
}
