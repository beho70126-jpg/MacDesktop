#pragma once
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include "controls.h"
#include "search.h"
#include "transport.h"
#include "tray.h"

// Resolve the default device for each interaction. Do not retain a stale endpoint
// after the user changes headphones or unplugs a display.
static float endpointLevel(float requested=-1){
    IMMDeviceEnumerator* enumerator=nullptr;
    IMMDevice* device=nullptr;
    IAudioEndpointVolume* volume=nullptr;
    float level=-1;
    if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&enumerator)))&&
        SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender,eMultimedia,&device))&&
        SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,(void**)&volume))){
        if(requested>=0)volume->SetMasterVolumeLevelScalar(clamp(requested,0.f,1.f),nullptr);
        if(FAILED(volume->GetMasterVolumeLevelScalar(&level)))level=-1;
    }
    drop(volume);drop(device);drop(enumerator);
    return level;
}
// "Документ Word · 24 КБ · Вчера · Документы" under the name of a found file.
static wstring fileLine(const wstring& path){
    WIN32_FILE_ATTRIBUTE_DATA a{};auto cut=path.rfind(L'\\');auto up=path.substr(0,cut);up=up.substr(up.rfind(L'\\')+1);
    if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a))return up;
    bool dir=a.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY;wstring out=ru(L"Папка");
    if(!dir){
        SHFILEINFOW info{};SHGetFileInfoW(path.c_str(),FILE_ATTRIBUTE_NORMAL,&info,sizeof(info),SHGFI_TYPENAME|SHGFI_USEFILEATTRIBUTES);
        out=info.szTypeName+wstring(L"  ·  ")+amount(ULONGLONG(a.nFileSizeHigh)<<32|a.nFileSizeLow);
    }
    FILETIME local;SYSTEMTIME t{};FileTimeToLocalFileTime(&a.ftLastWriteTime,&local);FileTimeToSystemTime(&local,&t);
    SYSTEMTIME now=today;now.wHour=now.wMinute=now.wSecond=now.wMilliseconds=0;t.wHour=t.wMinute=t.wSecond=t.wMilliseconds=0;
    FILETIME x,y;SystemTimeToFileTime(&now,&x);SystemTimeToFileTime(&t,&y);
    auto day=[](FILETIME f){return (LONGLONG(f.dwHighDateTime)<<32|f.dwLowDateTime)/864000000000LL;};LONGLONG ago=day(x)-day(y);
    out+=L"  ·  "+(ago==0?wstring(ru(L"Сегодня")):ago==1?wstring(ru(L"Вчера")):dayMonth(t.wDay,t.wMonth,t.wYear==today.wYear?0:t.wYear));
    return out+L"  ·  "+up;
}
struct Quick {
    enum Page {Centre,Sound,Month,Tray};
    enum {Day=800,AddEvent=840,Alarms,Event=850,Night=701,Silence,Saver,Awake,Back,Earlier,Later,Now,Zone=710,AddZone=713,Output=720,Chip=730,Shoot=740,Record,Before,Toggle,After,SoundMore,
        Master=500,Light=501,App=510,TrayItem=2000};
    vector<traybox::Item> trayItems;
    static constexpr int trayColumns=6;
    struct TileInfo {int id;wchar_t glyph;const wchar_t* name;};
    // The first two places and the last one are long, the others are round.
    static inline const TileInfo tiles[Pref::tileCount]={
        {75,0xe701,ru(L"Сеть")},{76,0xe702,L"Bluetooth"},{27,0xe793,ru(L"Тёмная тема")},{Night,0xf08c,ru(L"Ночной свет")},
        {35,0xe80a,ru(L"Виджеты")},{77,0xe7f4,ru(L"Дисплей")},{37,0xe90e,ru(L"Прятать док")},{Awake,0xec32,ru(L"Не спать")},
        {Saver,0xe863,ru(L"Экономия")},{106,0xe790,ru(L"Оформление")},{Shoot,0xe722,ru(L"Снимок")},{Record,0xe714,ru(L"Запись экрана")},{Silence,0xe708,ru(L"Не беспокоить")}};
    static constexpr float width=392;
    static constexpr float searchWidth=640,searchHeight=482;
    static inline const wchar_t* const chips[]={ru(L"Всё"),ru(L"Программы"),ru(L"Файлы"),ru(L"Действия"),ru(L"Интернет")};
    bool search=false,hasPlayer=false,muted=false,saver=false,online=true;
    const Track* song=nullptr;
    Picture cover;shared_ptr<vector<BYTE>> art; // the cover and the bytes it was made from
    int page=Centre,light=-1,shift=0; // shift: months away from the current one
    int filter=0;     // the chosen chip of the search
    int day=0;        // the chosen day of the month on show, 0: today
    Moment shown()const{
        int all=today.wYear*12+today.wMonth-1+shift;
        return {all/12,all%12+1,day?day:shift?1:int(today.wDay)};
    }
    static vector<int> eventsOf(const Moment& d){
        vector<int> out;for(int i=0;i<int(planner.events.size());i++)if(planner.events[i].when.daysFrom(d)==0)out.push_back(i);
        return out;
    }
    int hot=-1,selected=0,wheelRemainder=0;
    int carried=-1;   // the place of the tile under the pressed button
    bool carrying=false;
    Point grip{};
    float level=-1;
    wstring query;
    vector<pair<Box,int>> buttons;
    vector<pair<Box,int>> tracks; // the sliders
    vector<int> matches;  // items of the dock, or Other + the number in found
    vector<Found> found;
    static constexpr int Other=1000,OtherRow=4000;
    static int rowId(int match){return match<Other?200+match:OtherRow+match-Other;}
    motion::Tween hover,marker;
    void step(int direction,double t){
        if(matches.empty())return;
        selected=clamp(selected+direction,0,int(matches.size())-1);
        marker.aim(t,float(min(selected,5)),motion::options.desktop?145:0);
    }
    bool wheel(int delta,double t){
        wheelRemainder+=delta;
        int steps=wheelRemainder/WHEEL_DELTA;
        wheelRemainder%=WHEEL_DELTA;
        if(!steps)return false;
        step(-steps,t);return true;
    }
    static int rows(size_t n,int most){return min(int(n),most);}
    float w()const{return search?searchWidth:width;}
    float lower()const{return light<0?406:490;} // the top of the sound tile
    float h()const{
        if(search)return searchHeight;
        if(page==Sound)return 208+42*rows(mixer.outputs.size(),5)+(mixer.apps.empty()?0:42+44*rows(mixer.apps.size(),6));
        if(page==Tray)return 126+56*max(1,(int(trayItems.size())+trayColumns-1)/trayColumns);
        if(page==Month)return 408+42*min(3,prefs.zones()+1)+76+36*rows(eventsOf(shown()).size(),4);
        return lower()+136;
    }
    static bool passes(int filter,Found::Kind k){
        return !filter||(filter==1&&k==Found::Program)||(filter==2&&(k==Found::Path||k==Found::Note))||
            (filter==3&&(k==Found::Do||k==Found::Copy))||(filter==4&&k==Found::Web);
    }
    // keep: more results have arrived, the user may already stand on one of them.
    void match(bool keep=false){
        int old=keep?selected:0;
        matches.clear();wheelRemainder=0;found=findAll(query,true);
        if(query.empty())for(auto& id:usage.top(3))if(auto app=launcher.appOf(id))found.push_back({Found::Program,app->name,ru(L"Часто открываете"),id});
        for(auto& f:found)if(f.kind==Found::Path)f.note=fileLine(f.value);
        auto add=[&](bool first){
            for(int i=0;i<int(found.size());i++){
                auto& f=found[i];if((f.kind==Found::Copy||query.empty())!=first||!passes(filter,f.kind))continue;
                if(f.kind==Found::Program&&any_of(matches.begin(),matches.end(),[&](int m){return m<Other&&sameName(itemName(m),f.title);}))continue;
                matches.push_back(Other+i);
            }
        };
        add(true);
        // Everything of ours can be found, not only what lies in the dock.
        vector<int> all=order;for(int i=0;i<Count;i++)if(!inDock(i))all.push_back(i);
        if(filter<2)for(auto i:all){
            if(i<0||(!query.empty()&&!StrStrIW(itemName(i).c_str(),query.c_str())))continue;
            matches.push_back(i);
        }
        add(false);
        selected=clamp(old,0,max(0,int(matches.size())-1));marker.snap(float(min(selected,5)));
    }
    // The rest of the best name when it begins with the typed letters: "диск" -> "орд".
    wstring rest()const{
        if(query.empty()||matches.empty())return L"";
        int m=matches[selected];wstring name=m<Other?itemName(m):found[m-Other].kind==Found::Copy||found[m-Other].kind==Found::Web?L"":found[m-Other].title;
        return name.size()>query.size()&&sameName(name.substr(0,query.size()),query)?name.substr(query.size()):L"";
    }
    int hit(float x,float y)const{
        for(auto& [rect,id]:buttons)if(rect.has(x,y))return id;
        return -1;
    }
    static Box tileBox(int n){
        if(n<2)return {12,12+n*70.f,178,60};
        if(n==Pref::tileCount-1)return {196,322,184,64};
        return {12+(n-2)%4*101.33f,154+(n-2)/4*84.f,64,64};
    }
    static int tileAt(float x,float y){
        for(int i=0;i<Pref::tileCount;i++)if(tileBox(i).has(x,y))return i;
        return -1;
    }
    static bool wide(int n){return n<2||n==Pref::tileCount-1;}
    Box timerBox()const{return {12,lower()+84,178,40};}
    Box moreBox()const{return {202,lower()+84,178,40};}
    float slide(int id,float x)const{
        for(auto& [b,k]:tracks)if(k==id)return clamp((x-b.x)/b.w,0.f,1.f);
        return -1;
    }
    void draw(Canvas& c,double t){
        bool dark=prefs.dark;
        const Color fg=dark?white:ink,muted=dark?0xc1c6d4:0x555868,accent=accentColor();
        buttons.clear();tracks.clear();
        auto shape=[&](Box b,float r,int id,bool on=false){
            buttons.push_back({b,id});
            if(on)c.grad(b,r,accent,accent,.92f,1.f);
            else{
                c.box(b,r,dark?white:0xffffff,dark?.09f:.42f);
                if(hot==id)c.box(b,r,fg,.1f*hover.value(t));
            }
        };
        // The knob is a white oval, like on the phone.
        auto slider=[&](Box b,int id,float value,Color fill,Color track,float faint){
            float x=b.x+13+(b.w-26)*value,y=b.y+b.h/2;
            c.box(b,b.h/2,track,faint);c.box({b.x,b.y,x-b.x,b.h},b.h/2,fill);
            c.box({x-13,y-7.5f,26,17},8.5f,0,.14f);c.box({x-13,y-8.5f,26,17},8.5f,white);
            buttons.insert(buttons.begin(),{{b.x-9,b.y-14,b.w+20,35},id});tracks.push_back({b,id});
        };
        if(!search&&page==Centre){centre(c,t,slider);return;}
        Box outer{12,12,w()-24,h()-24};
        c.shadow(outer,26,.30f,1.f);frosted(c,outer,26);
        if(search)results(c,t,fg,muted,shape);
        else if(page==Tray)trayPage(c,fg,muted);
        else if(page==Sound)soundPage(c,fg,muted,accent,shape,slider);
        else monthPage(c,fg,muted,accent,shape);
    }
    // Plates of clear glass with nothing around them.
    template<class L>void centre(Canvas& c,double t,L slider){
        auto plate=[&](Box b,float r,int id){
            c.shadow(b,r,.22f,.75f);
            if(prefs.glass)glassPlate(c,b,r,clearGlass);else{c.grad(b,r,0x43444f,0x2b2c36);c.box(b,r,white,.16f,1);}
            if(id>=0){buttons.push_back({b,id});if(hot==id)c.box(b,r,white,.12f*hover.value(t));}
        };
        for(int n=0;n<Pref::tileCount;n++){
            auto& tile=tiles[prefs.tile[n]];Box b=tileBox(n);
            bool on=tile.id==27?prefs.dark:tile.id==35?prefs.widgets:tile.id==37?prefs.autoHide:tile.id==Saver?saver:tile.id==Awake?awake:tile.id==Record?!barRecord.empty():
                tile.id==75?online:tile.id==76&&bluetoothHere;
            bool lifted=carrying&&carried==n;if(lifted)b.y-=4;
            plate(b,b.h/2,tile.id);
            if(wide(n)){
                float y=b.y+b.h/2;Color tone=tile.id==Silence?0x6a5cf0:0x0978ed;bool lit=on||tile.id==Silence;
                c.dot(b.x+b.h/2,y,21,white,lit?1:.24f);c.sym(tile.glyph,{b.x+b.h/2-21,y-21,42,42},19,lit?tone:white);
                float x=b.x+b.h/2+29,room=b.x+b.w-x-10;
                const wchar_t* note=tile.id==75?online?ru(L"Подключено"):ru(L"Нет связи"):tile.id==76?on?ru(L"Включён"):ru(L"Выключен"):tile.id==Silence?ru(L"Открыть"):on?ru(L"Включено"):ru(L"Выключено");
                bool plain=tile.id==77||tile.id==106||tile.id==Shoot||tile.id==Record||tile.id==Night;if(plain)note=ru(L"Открыть");
                c.text(tile.name,{x,y-19,room,20},14,white,650);c.text(note,{x,y,room,19},12.5f,white,450,0,.82f);
            }else{
                if(on)c.dot(b.x+32,b.y+32,31,white,.95f);
                c.sym(tile.glyph,b,23,on?0x1c1d24:white);
                if(hot==tile.id&&!lifted){
                    // The name appears under the button.
                    float w=Canvas::textWidth(tile.name,11.5f,600)+4,x=clamp(b.x+32-w/2,6.f,width-6-w);
                    c.text(tile.name,{x+.5f,b.y+65.5f,w,17},11.5f,0,600,1,.6f*hover.value(t));c.text(tile.name,{x,b.y+65,w,17},11.5f,white,600,1,hover.value(t));
                }
            }
            if(lifted)c.box(b,b.h/2,white,.9f,2);
        }
        // What is playing.
        Box m{202,12,178,130};plate(m,30,149);
        bool has=song&&song->active();
        if(has&&song->art&&song->art!=art&&song->art->size()==128*128*4){art=song->art;cover={128,128,*art};}
        Box pic{216,26,46,46};
        if(has&&song->art&&cover.w)c.clipped(pic,10,[&]{drawPicture(c,cover,pic,true);});
        else{c.box(pic,10,white,.18f);c.sym(0xe8d6,pic,20,white,.9f);}
        c.text(has?song->title:ru(L"Ничего"),{270,28,102,21},14,white,650);
        c.text(has?song->artist:ru(L"не играет"),{270,48,102,20},12.5f,white,450,0,.82f);
        const pair<int,wchar_t> keys[]={{Before,0xeb9e},{Toggle,has&&song->playing?wchar_t(0xf8ae):wchar_t(0xf5b0)},{After,0xeb9d}};
        for(int j=0;j<3;j++){
            Box b{216+j*50.f,88,50,42};
            if(has)buttons.insert(buttons.begin(),{b,keys[j].first});
            if(has&&hot==keys[j].first)c.dot(b.x+25,b.y+21,20,white,.18f*hover.value(t));
            c.sym(keys[j].second,b,j==1?24:20,white,has?1:.4f);
        }
        if(light>=0){
            plate({12,406,368,74},30,77);c.text(ru(L"Дисплей"),{32,412,200,26},14,white,650);
            c.sym(0xe706,{28,440,22,28},13,white);c.sym(0xe706,{340,440,28,28},19,white);
            slider({58,450,274,7},Light,light/100.f,white,white,.28f);
        }
        float y=lower();plate({12,y,368,74},30,74);
        c.text(ru(L"Звук"),{32,y+6,200,26},14,white,650);
        c.sym(muted?0xe74f:0xe992,{28,y+34,22,28},15,white);
        if(level>=0){slider({58,y+44,226,7},Master,level,white,white,.28f);c.sym(0xe995,{288,y+34,28,28},18,white);}
        else c.text(ru(L"Звуковых устройств нет"),{58,y+34,230,28},13.5f,white,450);
        c.dot(346,y+37,20,white,hot==74?.34f:.2f);c.sym(0xe7f6,{326,y+17,40,40},18,white);
        auto pill=[&](Box b,int id,wchar_t glyph,const wchar_t* name){
            plate(b,20,id);float w=Canvas::textWidth(name,13.5f,600)+26,x=b.x+(b.w-w)/2;
            c.sym(glyph,{x,b.y,18,b.h},15,white);c.text(name,{x+26,b.y,w,b.h},13.5f,white,600);
        };
        pill(timerBox(),146,0xe916,ru(L"Таймер"));pill(moreBox(),200+Settings,0xe713,ru(L"Настройки"));
    }
    template<class S>void results(Canvas& c,double t,Color fg,Color muted,S shape){
        c.sym(0xe721,{30,22,40,50},22,muted);
        if(query.empty())c.text(ru(L"Программы, файлы, 12*7, 5 км"),{80,21,520,50},22,muted,400);
        else{
            float w=Canvas::textWidth(query,22,450);auto more=rest();
            c.text(query,{80,21,520,50},22,fg,450);c.line(82+w,34,82+w,59,1.6f,accentColor());
            if(w<440)c.text(more.empty()?L"":more+ru(L"  —  Открыть"),{84+w,21,516-w,50},22,muted,400,0,.75f);
        }
        float x=30;
        for(int i=0;i<5;i++){
            float w=Canvas::textWidth(chips[i],13.5f,600)+28;Box b{x,76,w,30};
            buttons.push_back({b,Chip+i});c.box(b,15,fg,filter==i?.20f:hot==Chip+i?.13f:.07f);
            c.text(chips[i],b,13.5f,filter==i?fg:muted,600,1);x+=w+8;
        }
        if(matches.empty()){
            c.sym(0xe721,{245,210,150,64},40,muted);c.text(ru(L"Ничего не найдено"),{80,275,480,42},17,fg,600,1);return;
        }
        int first=max(0,selected-5);
        c.box({24,118+57*marker.value(t),592,55},14,fg,prefs.dark?.15f:.11f);
        for(int n=first;n<int(matches.size())&&n<first+6;n++){
            int i=matches[n];float y=118+57*(n-first);Box row{24,y,592,55};
            buttons.push_back({row,rowId(i)});
            if(n!=selected&&hot==rowId(i))c.box(row,14,fg,.06f);
            wstring name,note;Box pic{36,y+7,41,41};
            if(i>=Other){
                auto& f=found[i-Other];name=f.title;note=f.note;
                wstring from=f.kind==Found::Program?L"shell:AppsFolder\\"+f.value:f.kind==Found::Path?f.value:L"";
                auto image=from.empty()?nullptr:launcher.icons.get(from,96);
                static const Color tones[]={0xff9500,0x7f8cff,0x5b6ee8,0x169be5,0xe0a100,0x2f9e5b};
                if(image&&image->w)drawPicture(c,*image,pic,false);
                else{c.grad(pic,10,tones[f.kind],tones[f.kind],1,.78f,true);c.sym(f.glyph?f.glyph:0xe80a,pic,19,white);}
            }else{itemIcon(c,i,pic.x,pic.y,41);name=itemName(i);note=i>=Count?ru(L"Программа"):L"MacDesktop";}
            c.text(name,{90,y+7,480,23},15.5f,fg,600);c.text(note,{90,y+28,480,20},12.5f,muted,450);
            if(n==selected)c.sym(0xe751,{572,y,34,55},15,muted);
        }
    }
    // The icons programs keep next to the Windows clock.
    void trayPage(Canvas& c,Color fg,Color muted){
        c.text(ru(L"Значки программ"),{32,20,300,36},17,fg,650);
        const float step=344.f/trayColumns;wstring note=ru(L"Правая кнопка открывает меню программы");
        for(int i=0;i<int(trayItems.size());i++){
            Box b{24+i%trayColumns*step,58+i/trayColumns*56.f,step,54};buttons.push_back({b,TrayItem+i});
            if(hot==TrayItem+i){c.box({b.x+2,b.y,b.w-4,b.h},12,fg,.12f);if(!trayItems[i].tip.empty())note=trayItems[i].tip;}
            const float d=min(26.f,float(max(16,trayItems[i].pic->w)));
            drawPicture(c,*trayItems[i].pic,{b.x+(b.w-d)/2,b.y+(b.h-d)/2,d,d},false);
        }
        if(trayItems.empty())c.text(ru(L"Здесь пока пусто"),{24,58,344,54},14,muted,500,1);
        for(auto& ch:note)if(ch==L'\n'||ch==L'\r')ch=L' ';
        c.text(note,{32,h()-48,328,28},12.5f,muted,500);
    }
    template<class S,class L>void soundPage(Canvas& c,Color fg,Color muted,Color accent,S shape,L slider){
        c.text(ru(L"Звук"),{32,22,200,36},17,fg,650);
        shape({330,25,30,30},15,Back);c.sym(0xe711,{330,25,30,30},10,fg);
        c.sym(this->muted?0xe74f:0xe992,{28,62,26,30},16,muted);c.sym(0xe995,{338,62,28,30},19,muted);
        if(level>=0)slider({62,74,268,7},Master,level,accent,fg,.16f);
        auto rule=[&](float y){c.line(32,y,360,y,1,fg,.12f);};
        rule(106);c.text(ru(L"Вывод"),{32,112,200,28},13.5f,muted,600);
        float y=142;
        for(int i=0;i<rows(mixer.outputs.size(),5);i++,y+=42){
            auto& o=mixer.outputs[i];Box row{22,y,348,40};
            buttons.push_back({row,Output+i});if(hot==Output+i)c.box(row,12,fg,.08f);
            auto has=[&](const wchar_t* a){return StrStrIW(o.name.c_str(),a);};
            wchar_t glyph=has(L"наушник")||has(L"headphone")||has(L"airpods")||has(L"гарнитур")||has(L"навушник")||has(L"гарнітур")||has(L"kopfhörer")||has(L"slúchad")||has(L"耳机")||has(L"headset")?0xe7f6:has(L"монитор")||has(L"display")||has(L"hdmi")||has(L"nvidia")?0xe7f4:0xe7f5;
            c.dot(46,y+20,15,o.now?accent:fg,o.now?1:.14f);c.sym(glyph,{31,y+5,30,30},15,o.now?white:fg);
            c.text(o.name,{72,y,288,40},14,fg,o.now?600:450);
        }
        if(!mixer.apps.empty()){
            rule(y+4);c.text(ru(L"Программы"),{32,y+8,200,28},13.5f,muted,600);y+=42;
            for(int i=0;i<rows(mixer.apps.size(),6);i++,y+=44){
                auto& a=mixer.apps[i];auto image=a.path.empty()?nullptr:launcher.icons.get(a.path,64);Box pic{31,y+8,28,28};
                if(image&&image->w)drawPicture(c,*image,pic,false);else{c.box(pic,8,fg,.14f);c.sym(a.path.empty()?0xe767:0xe8d6,pic,14,fg);}
                c.text(a.name,{70,y,108,44},13.5f,fg,500);slider({184,y+18,174,7},App+i,a.level,accent,fg,.16f);
            }
        }
        rule(y+4);Box more{22,y+10,348,38};buttons.push_back({more,SoundMore});if(hot==SoundMore)c.box(more,12,fg,.08f);
        c.text(ru(L"Параметры звука…"),{32,y+10,300,38},14,fg,500);
    }
    template<class S>void monthPage(Canvas& c,Color fg,Color muted,Color accent,S shape){
        const wchar_t* titles[]={ru(L"Январь"),ru(L"Февраль"),ru(L"Март"),ru(L"Апрель"),ru(L"Май"),ru(L"Июнь"),ru(L"Июль"),ru(L"Август"),
            ru(L"Сентябрь"),ru(L"Октябрь"),ru(L"Ноябрь"),ru(L"Декабрь")};
        int all=today.wYear*12+today.wMonth-1+shift,year=all/12,month=all%12+1;
        c.text(language()==Zh?to_wstring(year)+L"年"+titles[month-1]:titles[month-1]+wstring(L" ")+to_wstring(year),{32,24,190,40},20,fg,650);
        if(shift){shape({233,27,35,35},17,Now);c.dot(250.5f,44.5f,4,accent);}
        shape({278,27,35,35},17,Earlier);c.sym(0xe76b,{278,27,35,35},13,fg);
        shape({323,27,35,35},17,Later);c.sym(0xe76c,{323,27,35,35},13,fg);
        const float step=47.5f,line=37;
        for(int j=0;j<7;j++)c.text(days[(j+1)%7],{29+j*step,72,step,24},12,j>4?0xff5b52:muted,600,1);
        int first=weekday(year,month,1),count=monthDays(year,month);
        for(int d=1;d<=count;d++){
            int p=d-1+first;float x=29+p%7*step,y=98+p/7*line;
            bool now=!shift&&d==today.wDay;Box cell{x+4,y,step-8,line};
            buttons.push_back({cell,Day+d});
            if(now)c.dot(x+step/2,y+line/2,16,0xff443e);else if(hot==Day+d)c.dot(x+step/2,y+line/2,16,fg,.10f);
            if(day==d&&!now)c.dot(x+step/2,y+line/2,16,accent,1,1.6f);else if(day==d)c.dot(x+step/2,y+line/2,18.5f,accent,1,1.6f);
            if(!eventsOf({year,month,d}).empty())c.dot(x+step/2,y+line-2.5f,2,accent);
            c.text(to_wstring(d),{x,y,step,line},15,now?white:p%7>4?muted:fg,now?650:500,1);
        }
        float y=98+6*line+4;
        auto here=shown();auto list=eventsOf(here);
        c.text(dayMonth(here.day,here.month),{32,y,150,32},14,fg,650);
        shape({202,y+1,160,30},15,AddEvent);c.sym(0xe710,{210,y+1,24,30},11,fg);c.text(ru(L"Событие"),{238,y+1,116,30},13.5f,fg,550);y+=36;
        for(int n=0;n<rows(list.size(),4);n++,y+=36){
            auto& e=planner.events[list[n]];Box row{29,y,333,33};
            buttons.push_back({row,Event+list[n]});if(hot==Event+list[n])c.box(row,10,fg,.08f);
            c.box({35,y+7,3.5f,19},1.7f,accent);
            c.text(e.when.hour<0?ru(L"Весь день"):e.when.time(),{46,y,68,33},12.5f,muted,550);c.text(e.text,{116,y,238,33},14,fg,500);
        }
        {
            int on=int(count_if(planner.alarms.begin(),planner.alarms.end(),[](auto& a){return a.on;}));
            shape({29,y,333,36},11,Alarms);c.sym(0xea8f,{36,y,30,36},14,fg);c.text(ru(L"Будильники"),{72,y,170,36},14,fg,550);
            c.text(on?ru(L"включено: ")+to_wstring(on):ru(L"нет"),{230,y,120,36},12.5f,muted,500,2);y+=42;
        }
        SYSTEMTIME utc;GetSystemTime(&utc);
        for(int i=0;i<3;i++)if(prefs.zone[i]>=0){
            auto& z=zones::cities[prefs.zone[i]];
            shape({29,y,333,36},11,Zone+i);
            c.text(z.name,{44,y,150,36},14,fg,600);
            c.text(zones::difference(z,utc),{150,y,120,36},12.5f,muted,500,2);
            c.text(zones::clock(z,utc),{276,y,72,36},15,fg,650,2);y+=42;
        }
        if(prefs.zones()<3){
            shape({29,y,333,36},11,AddZone);c.sym(0xe710,{36,y,30,36},12,fg);
            c.text(ru(L"Время в другом городе"),{72,y,270,36},14,fg,550);y+=42;
        }
        shape({29,y,333,36},11,38);c.sym(0xe917,{36,y,30,36},14,fg);
        c.text(ru(L"Часы на весь экран"),{72,y,270,36},14,fg,550);
    }
};
static Quick quick;
