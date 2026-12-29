#pragma once
#include "icons.h"
#include "weather.h"
#include "glass.h"
#include "motion.h"
#include "dock.h"
#include "sensors.h"
// The switches of the settings pages. Those marked false are extras the user turns on.
enum WidgetKind {MonthW,WeatherW,ArtW,NoteW,TodoW,BatteryW,LoadW,DiskW,HoursW,CountdownW,WorldW,PlayerW,SunW,MoneyW,ClockW,WidgetKinds};
constexpr bool widgetWide[WidgetKinds]={false,false,true,false,false,false,false,false,true,false,false,true};
static const wchar_t* const widgetNames[WidgetKinds]={ru(L"Календарь"),ru(L"Часы и погода"),ru(L"Картинка"),ru(L"Заметка"),ru(L"Дела"),ru(L"Заряд"),
    ru(L"Компьютер"),ru(L"Место на диске"),ru(L"Погода по часам"),ru(L"Обратный отсчёт"),ru(L"Мировое время"),ru(L"Плеер"),ru(L"Восход и закат"),ru(L"Курс валют"),ru(L"Часы")};
static const wchar_t* const clockFaces[]={ru(L"Со стрелками"),ru(L"Только цифры"),ru(L"Американские, AM и PM"),ru(L"Римский циферблат"),ru(L"Римские цифры")};
// What the currency widget can show, and the parts of the computer widget.
constexpr const char* moneyCodes[]={"USD","EUR","RUB","GBP","UAH","PLN","CZK","CHF","CNY","JPY","TRY","KZT"};
static const wchar_t* const loadNames[]={ru(L"Процессор"),ru(L"Память"),ru(L"Видеокарта")};
enum Flag {UseExplorer,DockPeek,DockWheel,DockBadges,DockGroups,DockSets,
    TimerSound,SeePrivacy,SeeKeys,SeeDownloads,NetSpeed,CoverTone,
    BarSearch,BarSound,BarNet,BarLang,BarLoad,BarBlue,BarPercent,BarZone,BarTray,
    MoneyNet,SpaceLook,FileColumns,FileInfo,WindowKeys,SwitchKey,DimOthers,
    WeatherWall,DailyWall,LiveWall,MovingWall,WallAccent,EveningDark,UiSounds,GameMode,AllScreens,QuietCards,StackCards,GlassLight,FlagCount};
// What a corner of the screen does when the pointer rests in it.
enum CornerAction {NoCorner,CornerWindows,CornerDesktop,CornerMenu,CornerLock,CornerClock,CornerCentre,CornerActions};
static const wchar_t* const cornerNames[]={ru(L"Ничего"),ru(L"Все окна"),ru(L"Рабочий стол"),ru(L"Меню программ"),ru(L"Заблокировать"),ru(L"Экран часов"),ru(L"Пункт управления")};
static const wchar_t* const cornerPlaces[]={ru(L"Сверху слева"),ru(L"Сверху справа"),ru(L"Снизу слева"),ru(L"Снизу справа")};
struct FlagInfo {const char* key;const wchar_t* title;bool on;};
static const FlagInfo flags[FlagCount]={
    {"UseExplorer",ru(L"Папки в Проводнике"),true},{"DockPeek",ru(L"Превью окон"),true},
    {"DockWheel",ru(L"Колёсико листает окна"),true},{"DockBadges",ru(L"Число непрочитанных"),true},
    {"DockGroups",ru(L"Разделители"),false},{"DockSets",ru(L"Наборы значков"),false},
    {"TimerSound",ru(L"Звук таймера"),true},{"SeePrivacy",ru(L"Микрофон и камера"),true},
    {"SeeKeys",ru(L"Язык и Caps Lock"),true},{"SeeDownloads",ru(L"Скачивание файлов"),true},
    {"NetSpeed",ru(L"Скорость интернета"),false},{"CoverTone",ru(L"Цвет от обложки"),false},
    {"BarSearch",ru(L"Поиск"),true},{"BarSound",ru(L"Громкость"),true},{"BarNet",ru(L"Сеть"),true},{"BarLang",ru(L"Язык ввода"),true},
    {"BarLoad",ru(L"Процессор и память"),true},{"BarBlue",L"Bluetooth",true},{"BarPercent",ru(L"Проценты заряда"),true},
    {"BarZone",ru(L"Время второго города"),false},{"BarTray",ru(L"Трей Windows"),true},
    {"MoneyNet",ru(L"Курсы валют в поиске"),false},
    {"SpaceLook",ru(L"Просмотр по пробелу"),true},{"FileColumns",ru(L"Файлы колонками"),false},{"FileInfo",ru(L"Сведения о файле"),false},
    {"WindowKeys",ru(L"Ctrl+Alt+стрелки и пробел"),true},{"SwitchKey",ru(L"Переключатель на Alt+Ё"),true},{"DimOthers",ru(L"Затемнять остальные"),false},
    {"WeatherWall",ru(L"Картинка по погоде"),false},{"DailyWall",ru(L"Новая картинка каждый день"),false},{"LiveWall",ru(L"Живой фон"),false},{"MovingWall",ru(L"Видео и GIF двигаются"),true},
    {"WallAccent",ru(L"Акцент от картинки"),false},{"EveningDark",ru(L"Тёмная тема вечером"),false},{"UiSounds",ru(L"Звуки интерфейса"),false},{"GameMode",ru(L"Игровой режим"),true},{"AllScreens",ru(L"На всех мониторах"),true},
    {"QuietCards",ru(L"Виджеты бледнеют за окном"),true},{"StackCards",ru(L"Стопка виджетов"),false},{"GlassLight",ru(L"Блик идёт за курсором"),true}};
struct Pref {
    bool on[FlagCount];
    int dockSet=0;
    static constexpr int tileCount=13;
    int tile[tileCount];        // the order of the control centre
    int zone[3]{-1,-1,-1};      // other cities in the calendar
    int logo=0;                 // the first button of the bar
    int corner[4]{};
    int zones()const{return (zone[0]>=0)+(zone[1]>=0)+(zone[2]>=0);}
    void resetTiles(){for(int i=0;i<tileCount;i++)tile[i]=i;}
    Pref(){for(int i=0;i<FlagCount;i++)on[i]=flags[i].on;resetTiles();resetPosition();fill(begin(widgetSize),end(widgetSize),1);}
    int side=0;
    int iconSize=0,fileSize=73;  // of the dock, 0: by the screen; of the grid of files
    int clockFace=0,loadRows=7;  // the look of the clock, the rows of the computer widget as bits
    int disks=0,money=0;         // chosen drives and currencies as bits, 0: the usual ones
    int moneyTo=0;               // the currency the others are counted in, from 1. 0: of the region
    unsigned note=0;             // the title of the chosen note as a number, 0: the newest note
    int wallHidden=0;            // built-in backgrounds taken out of the gallery, as bits
    bool zoom=true,hideFull=true,panel=true,widgets=true,dark=false,glass=true,hideTask=true;
    bool autoHide=false,wall=true,startMenu=true,lockScreen=true;
    bool daylight=true; // the background follows the time of day
    bool greeted=false; // "hello" was shown once
    bool asked=false; // the place for the weather was already asked once
    bool solo=false,islandFull=false,satellite=true; // the capsule: without the bar, over full-screen programs, second circle
    bool widgetOn[WidgetKinds]{true,true,true};
    int widgetSize[WidgetKinds]; // 0 small, 1 normal, 2 large, 3 very large
    int bar=0; // 0 floating pill, 1 black strip, 2 transparent strip, 3 separate pills
    int accent=0,backdrop=0,art=0,capsule=0;
    int widgetX[WidgetKinds],widgetY[WidgetKinds];
    int stack=1<<MonthW|1<<WeatherW,stackTop=0,stackX=-1,stackY=-1; // widgets on one place as bits, the one on show, the place
    void resetPosition(){for(int j=0;j<WidgetKinds;j++)widgetX[j]=widgetY[j]=-1;stackX=stackY=-1;}
    int own=0;                         // what this further monitor has of its own, as bits
    wstring picture;                   // only in "common"
    static inline shared_ptr<Pref> common; // the values of all monitors, kept beside our own ones
    static int groupOf(const wchar_t* key){
        auto in=[&](initializer_list<const wchar_t*> list){return any_of(list.begin(),list.end(),[&](auto k){return !wcscmp(k,key);});};
        return !wcsncmp(key,L"Widget",6)||in({L"ClockFace",L"LoadRows",L"Disks",L"Money",L"MoneyTo",L"Note",L"Art"})?screen::OwnWidgets:
            in({L"Wallpaper",L"Backdrop",L"Daylight",L"Picture",L"WeatherWall",L"DailyWall",L"LiveWall",L"MovingWall"})?screen::OwnWall:
            in({L"Side",L"IconSize",L"Zoom",L"AutoHide",L"Panel",L"Bar"})?screen::OwnBar:-1;
    }
    wstring fileOf(const wchar_t* key)const{int g=own?groupOf(key):-1;return g>=0&&own>>g&1?screen::ownFile(screen::key(),g):ini;}
    // The same groups again: takes them from other settings.
    void take(const Pref& p,int groups){
        if(groups>>screen::OwnWidgets&1){
            widgets=p.widgets;clockFace=p.clockFace;loadRows=p.loadRows;disks=p.disks;money=p.money;moneyTo=p.moneyTo;note=p.note;art=p.art;
            stack=p.stack;stackTop=p.stackTop;stackX=p.stackX;stackY=p.stackY;
        for(int i=0;i<WidgetKinds;i++){widgetOn[i]=p.widgetOn[i];widgetSize[i]=p.widgetSize[i];widgetX[i]=p.widgetX[i];widgetY[i]=p.widgetY[i];}
        }
        if(groups>>screen::OwnWall&1){wall=p.wall;backdrop=p.backdrop;daylight=p.daylight;for(int f:{WeatherWall,DailyWall,LiveWall,MovingWall})on[f]=p.on[f];}
        if(groups>>screen::OwnBar&1){side=p.side;iconSize=p.iconSize;zoom=p.zoom;autoHide=p.autoHide;panel=p.panel;bar=p.bar;}
    }
    wstring fileKey(const wchar_t* key)const{
        wchar_t s[80]{};GetPrivateProfileStringW(L"Dock",key,L"",s,80,fileOf(key).c_str());return wcspbrk(s,L"\\/:*?")?L"":s;
    }
    void load(bool plain=false){
        if(!plain){
            common.reset();const int bits=screen::second?screen::own(screen::key()):0;
            if(bits){auto all=make_shared<Pref>();all->load(true);all->picture=Canvas::ownName;common=all;}
            own=bits;
        }
        motion::options.load();
        auto get=[&](const wchar_t* key,int def){return int(GetPrivateProfileIntW(L"Dock",key,def,fileOf(key).c_str()));};
        side=clamp(get(L"Side",0),0,2);
        iconSize=get(L"IconSize",get(L"Compact",0)==1?42:0);if(iconSize)iconSize=clamp(iconSize,32,128);
        fileSize=clamp(get(L"FileSize",73),48,160);clockFace=clamp(get(L"ClockFace",0),0,int(size(clockFaces))-1);
        loadRows=get(L"LoadRows",7)&7;if(!loadRows)loadRows=7;
        disks=get(L"Disks",0)&0x3ffffff;money=get(L"Money",0)&((1<<size(moneyCodes))-1);moneyTo=clamp(get(L"MoneyTo",0),0,int(size(moneyCodes)));note=unsigned(get(L"Note",0));wallHidden=get(L"HiddenWalls",0)&7;
        zoom=get(L"Zoom",1)!=0;hideFull=get(L"HideFull",1)!=0;
        panel=get(L"Panel",1)!=0;widgets=get(L"Widgets",1)!=0;dark=get(L"Dark",0)==1;
        glass=get(L"Glass",1)!=0;hideTask=get(L"HideTask",1)!=0;autoHide=get(L"AutoHide",0)==1;
        bar=clamp(get(L"Bar",get(L"Floating",1)?0:2),0,3);
        solo=get(L"IslandAlone",0)==1;islandFull=get(L"IslandFull",0)==1;satellite=get(L"IslandCircle",1)!=0;
        wall=get(L"Wallpaper",1)!=0;daylight=get(L"Daylight",1)!=0;
        startMenu=get(L"StartMenu",1)!=0;lockScreen=get(L"LockScreen",1)!=0;asked=get(L"WeatherAsked",0)==1;greeted=get(L"Greeted",0)==1;
        capsule=clamp(get(L"Capsule",0),0,2);
        accent=clamp(get(L"Accent",0),0,5);
        backdrop=clamp(get(L"Backdrop",0),0,3);
        Canvas::ownName=fileKey(L"Picture");Canvas::artName=fileKey(L"ArtPicture");Canvas::ownEdition++;
        // The picture of earlier versions, or one that came with saved settings, goes into the gallery.
        const wstring old=root+L"\\wallpaper.img";const bool lost=backdrop==3&&!exists(Canvas::ownPath());
        if((lost||!exists(Canvas::wallFolder()))&&exists(old)){
            CreateDirectoryW(Canvas::wallFolder().c_str(),nullptr);
            if(CopyFileW(old.c_str(),(Canvas::wallFolder()+L"\\img-0.img").c_str(),FALSE))Canvas::ownName=L"img-0.img";
        }
        if(backdrop==3&&!exists(Canvas::ownPath()))backdrop=0;
        art=clamp(get(L"Art",get(L"NightPhoto",0)),0,4);if(art==4&&!exists(Canvas::ownPath(Canvas::ownArt)))art=0;
        for(int i=0;i<FlagCount;i++)on[i]=get(wstring(flags[i].key,flags[i].key+strlen(flags[i].key)).c_str(),flags[i].on)!=0;
        dockSet=on[DockSets]?clamp(get(L"DockSet",0),0,2):0;
        logo=clamp(get(L"Logo",0),0,5);
        for(int i=0;i<4;i++)corner[i]=clamp(get((L"Corner"+to_wstring(i)).c_str(),0),0,CornerActions-1);
        for(int i=0,n=0;i<3;i++){
            int z=get((L"Zone"+to_wstring(i)).c_str(),-1);
            if(z>=0&&z<zones::count)zone[n++]=z;
        }
        wchar_t places[tileCount+2]{};unsigned seen=0;
        GetPrivateProfileStringW(L"Dock",L"Buttons",L"",places,tileCount+2,ini.c_str());
        for(int i=0;i<tileCount;i++)if(places[i]>=L'a'&&places[i]<L'a'+tileCount)seen|=1u<<(places[i]-L'a');
        if(wcslen(places)==tileCount&&seen==(1u<<tileCount)-1)for(int i=0;i<tileCount;i++)tile[i]=places[i]-L'a';
        stack=get(L"WidgetStack",stack)&((1<<WidgetKinds)-1);stackTop=clamp(get(L"WidgetStackTop",0),0,WidgetKinds-1);
        stackX=clamp(get(L"WidgetStackX",-1),-1,10000);stackY=clamp(get(L"WidgetStackY",-1),-1,10000);
        for(int i=0;i<WidgetKinds;i++){
            widgetOn[i]=get((L"Widget"+to_wstring(i)).c_str(),i<3)!=0;
            widgetSize[i]=clamp(get((L"WidgetSize"+to_wstring(i)).c_str(),1),0,3);
            widgetX[i]=clamp(get((L"WidgetX"+to_wstring(i)).c_str(),-1),-1,10000);
            widgetY[i]=clamp(get((L"WidgetY"+to_wstring(i)).c_str(),-1),-1,10000);
        }
    }
    void save(){
        if(own&&common){
            Pref all=*this;all.take(*common,own);all.write(ini,own>>screen::OwnWall&1?common->picture:Canvas::ownName);
            for(int g=0;g<screen::OwnKinds;g++)if(own>>g&1)write(screen::ownFile(screen::key(),g),Canvas::ownName);
        }else write(ini,Canvas::ownName);
        screen::tell(screen::Settings);
    }
    void write(const wstring& file,const wstring& wallpaper){
        wstring tmp=file+L".tmp";const int spoken=chosenLanguage(ini);
        auto f=_wfopen(tmp.c_str(),L"wb");
        if(!f){warn(ru(L"Настройки не удалось сохранить."));return;}
        int n=fprintf(f,"[Dock]\r\nSide=%d\r\nIconSize=%d\r\nZoom=%d\r\nHideFull=%d\r\n"
          "Panel=%d\r\nWidgets=%d\r\nDark=%d\r\nGlass=%d\r\nHideTask=%d\r\nAutoHide=%d\r\nNightPhoto=%d\r\n",
          side,iconSize,zoom,hideFull,panel,widgets,dark,glass,hideTask,autoHide,int(art==1));
        fprintf(f,"Capsule=%d\r\nFloating=%d\r\nBar=%d\r\nWallpaper=%d\r\nStartMenu=%d\r\n",capsule,int(!bar),bar,wall,startMenu);
        fprintf(f,"LockScreen=%d\r\nWeatherAsked=%d\r\nGreeted=%d\r\nDaylight=%d\r\n",lockScreen,asked,greeted,daylight);
        fprintf(f,"IslandAlone=%d\r\nIslandFull=%d\r\nIslandCircle=%d\r\n",solo,islandFull,satellite);
        fprintf(f,"Accent=%d\r\nBackdrop=%d\r\nArt=%d\r\nPicture=%ls\r\nArtPicture=%ls\r\nHiddenWalls=%d\r\n",accent,backdrop,art,wallpaper.c_str(),Canvas::artName.c_str(),wallHidden);
        fprintf(f,"FileSize=%d\r\nClockFace=%d\r\nLoadRows=%d\r\nDisks=%d\r\nMoney=%d\r\nMoneyTo=%d\r\nNote=%u\r\n",fileSize,clockFace,loadRows,disks,money,moneyTo,note);
        for(int i=0;i<FlagCount;i++)fprintf(f,"%s=%d\r\n",flags[i].key,on[i]);
        for(int i=0;i<4;i++)fprintf(f,"Corner%d=%d\r\n",i,corner[i]);
        fprintf(f,"DockSet=%d\r\nLogo=%d\r\nZone0=%d\r\nZone1=%d\r\nZone2=%d\r\nButtons=",dockSet,logo,zone[0],zone[1],zone[2]);
        for(int t:tile)fputc('a'+t,f);
        fputs("\r\n",f);
        for(int i=0;i<WidgetKinds;i++)fprintf(f,"Widget%d=%d\r\nWidgetX%d=%d\r\nWidgetY%d=%d\r\nWidgetSize%d=%d\r\n",
            i,widgetOn[i],i,widgetX[i],i,widgetY[i],i,widgetSize[i]);
        fprintf(f,"WidgetStack=%d\r\nWidgetStackTop=%d\r\nWidgetStackX=%d\r\nWidgetStackY=%d\r\n",stack,stackTop,stackX,stackY);
        if(spoken>=0)fprintf(f,"Language=%ls\r\n",langCodes[spoken]);
        bool saved=motion::options.write(f);
        bool ok=n>0&&saved&&fflush(f)==0&&!ferror(f);
        if(fclose(f)||!ok||!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            warn(ru(L"Ошибка сохранения настроек."));
    }
};
static Pref prefs;
static const wchar_t* const barNames[]={ru(L"Плавающая"),ru(L"Чёрная"),ru(L"Прозрачная"),ru(L"Раздельная")};
static bool barFlat(){return prefs.bar==1||prefs.bar==2;} // glued to the screen edge
static float barHeight(){return barFlat()?32:46;}
// The middle of the top edge. Its sides stay free for the buttons of maximised windows.
static float barEdge(float w){return max(0.f,min((w-760)/2,max(12.f,(w-1170)/2)));}
static float barMargin(float w){return barFlat()?0:barEdge(w);}
static float barTop(){return barFlat()?0:7;}
constexpr Color accents[]={0x0978ed,0x7650df,0xc82b75,0xd44038,0xb95b08,0x00866c};
constexpr int landscapes[]={2,6,3,Canvas::own};
static const wchar_t* const scenery[]={ru(L"Озеро"),ru(L"Альпы"),ru(L"Дюны"),ru(L"Своя картинка")};
static Color wallAccent=0; // the liveliest colour of the background
static Color accentColor(){return prefs.on[WallAccent]&&wallAccent?wallAccent:accents[prefs.accent];}
static Color liveliest(const uint32_t* px,int w,int h){
    double sum[12][4]{};
    for(int y=0;y<h;y+=max(1,h/90))for(int x=0;x<w;x+=max(1,w/160)){
        auto p=px[size_t(y)*w+x];double b=(p&255)/255.,g=(p>>8&255)/255.,r=(p>>16&255)/255.,hi=max({r,g,b}),lo=min({r,g,b}),d=hi-lo;
        if(d<.08)continue;
        double hue=hi==r?fmod((g-b)/d+6,6):hi==g?(b-r)/d+2:(r-g)/d+4,weight=d*d*hi;auto& s=sum[int(hue*2)%12];
        s[0]+=r*weight;s[1]+=g*weight;s[2]+=b*weight;s[3]+=weight;
    }
    auto best=max_element(begin(sum),end(sum),[](auto& a,auto& b){return a[3]<b[3];});auto& s=*best;if(s[3]<.5)return 0;
    double c[3]{s[0]/s[3],s[1]/s[3],s[2]/s[3]},hi=max({c[0],c[1],c[2]}),lo=min({c[0],c[1],c[2]});
    // Strong enough to be seen and dark enough for white letters.
    for(double& v:c)v=(v-lo)/max(.001,hi-lo)*.72+.12;
    double light=.30*c[0]+.59*c[1]+.11*c[2];if(light>.44)for(double& v:c)v*=.44/light;
    return Color(int(c[0]*255)<<16|int(c[1]*255)<<8|int(c[2]*255));
}
// The minute of the day that lights the background, in steps of ten, or -1 for the plain picture.
static int (*sunMap)(int)=nullptr; // moves the light to the real sunrise and sunset
static int dayMinute(){
    if(!prefs.daylight)return -1;
    int m=today.wHour*60+today.wMinute;return (sunMap?sunMap(m):m)/10*10;
}
// The picture on the desktop now. The weather or the date may choose it instead of the user.
static int wallNow(){
    bool own=exists(Canvas::ownPath());int code=meteo::current.code;
    if(prefs.on[WeatherWall]&&!meteo::city.empty()&&code>=0)return code<=1?2:(code>=71&&code<=77)||code==85||code==86?1:0;
    if(prefs.on[DailyWall]){
        int shown[4],n=0;for(int i=0;i<4;i++)if(i<3?!(prefs.wallHidden>>i&1):own)shown[n++]=i;
        tm t{};t.tm_year=today.wYear-1900;t.tm_mon=today.wMonth-1;t.tm_mday=today.wDay;t.tm_hour=12;return n?shown[mktime(&t)/86400%n]:prefs.backdrop;
    }
    return prefs.backdrop;
}

static void brand(Canvas& c,float x,float y,float scale,Color color);
static wstring activeName=ru(L"Файлы");
static bool ownApp=true,notesApp=false;
static int barHover=-1;
static motion::Tween barGlow[23];
static bool barFolded=false,explorerFront=false;
static bool barTrack=false;       // something is playing
static wstring barRecord;         // how long the recording lasts
static wstring barLanguage;       // "RU", the language of the program in front
static bool bluetoothHere=false;  // the computer has a Bluetooth radio
static shared_ptr<Picture> logoPicture;
constexpr wchar_t logos[]={0,0xe80f,0xe734,0xeb51,0xe945};
static void barLogo(Canvas& c,float x,float y,int kind,Color color){
    if(kind==5&&logoPicture&&logoPicture->w)c.clipped({x,y,22,22},6,[&]{drawPicture(c,*logoPicture,{x,y,22,22},true);});
    else if(kind>0&&kind<5)c.sym(logos[kind],{x-3,y,28,22},18,color);
    else brand(c,x,y,1.04f,color);
}
static vector<pair<Box,int>> barAreas;

// A panel with letters on it: strong frost, in the tone of the theme.
static void frosted(Canvas& c,Box b,float r){
    if(prefs.glass){glassPlate(c,b,r,prefs.dark?darkPanel:lightPanel);return;}
    c.grad(b,r,prefs.dark?0x30313e:0xf5f7ff,prefs.dark?0x171923:0xd8e2ef,1,1,true);c.box(b,r,white,prefs.dark?.26f:.78f,1);
}
// Takes what is on the screen under a window that is about to open. The window itself must be hidden.
static void backdrop(Canvas& c,int x,int y){
    c.behind=prefs.glass?Shot::screen({x,y,x+c.width,y+c.height}):nullptr;c.originX=x;c.originY=y;c.dropPanes();
}
// rest: the plate without magnification. The glass is worked out once for it and only stretched in the middle.
void glass(Canvas& c,Box b,float r,Box rest){
    c.shadow(b,r,.24,.7f);
    if(prefs.glass&&c.behind){stretchPlate(c,b,r,prefs.dark?darkDock:dockGlass,rest);return;}
    Color top=prefs.dark?0x555768:0xfefeff,bot=prefs.dark?0x141623:0xdbe0e9;
    if(prefs.glass){
        c.grad(b,r,top,bot,prefs.dark?.53f:.41f,prefs.dark?.68f:.27f);
        c.box({b.x+1.5f,b.y+1.5f,b.w-3,b.h-3},r-1.5f,white,.105,2);
        c.box(b,r,white,.52,1);
        if(b.w>b.h){
            c.line(b.x+r,b.y+.5f,b.x+b.w-r,b.y+.5f,1,white,.51);
            c.line(b.x+r,b.y+b.h-1,b.x+b.w-r,b.y+b.h-1,1,0x090b14,.17);
        }else c.line(b.x+1,b.y+r,b.x+1,b.y+b.h-r,1,white,.43);
    }else{
        c.grad(b,r,top,bot,.83,.76);c.box(b,r,white,.32,1);
    }
}
// Cache the resting sizes only. Magnified/animated icons remain vector drawn.
static void dockIcon(Canvas& c,int id,float x,float y,float d,int baseSize){
    if(id>=Count||abs(d-baseSize)>.01f||baseSize<16||baseSize>200){
        itemIcon(c,id,x,y,d);return;
    }
    int cell=baseSize+10;
    if(!c.atlas||c.atlasDay!=today.wDay||c.atlasSize!=baseSize){
        drop(c.atlas);
        Canvas strip(cell*6,cell*4);
        strip.begin();
        for(int i=0;i<Count;i++)icon(strip,i,cell*(i%6)+5,cell*(i/6)+4,baseSize);
        if(!strip.end()){icon(c,id,x,y,d);return;}
        auto format=D2D1::BitmapProperties(D2D1::PixelFormat(
            DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        check(c.rt->CreateBitmap(D2D1::SizeU(strip.width,strip.height),strip.pixels,strip.width*4,format,&c.atlas));
        c.atlasDay=today.wDay;c.atlasSize=baseSize;
    }
    float sx=cell*(id%6),sy=cell*(id/6);
    c.rt->DrawBitmap(c.atlas,Box{x-5,y-4,float(cell),float(cell)}.rect(),1,
        D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,Box{sx,sy,float(cell),float(cell)}.rect());
}

struct DockLayout {
    int x=0,y=0,w=0,h=0;
    float size=0,gap=0,unit=1,offset=0,base56=56;
    static constexpr float groupWidth=.35f; // of an icon with its gap
    Box base{},hits[mostIcons]{};
    float zoom[mostIcons]{};
    int hover=-1,bounce=-1,pressed=-1,again=0;
    double launched=0,last=0;
    float focus=-1,bump=0;
    motion::Spring magnify[mostIcons],shift[mostIcons],press[mostIcons];
    motion::Tween appear;
    static int count(){return int(order.size());}
    void reset(){
        hover=bounce=pressed=-1;focus=-1;last=bump=0;
        appear.snap(1);
        for(int j=0;j<mostIcons;j++){
            zoom[j]=0;magnify[j].snap();shift[j].snap();press[j].snap();
        }
    }
    void enter(double time){
        if(motion::options.dock)appear.play(time,0,1,490);
        else appear.snap(1);
    }
    // With wait the icon keeps jumping until the program shows a window, five times at most.
    void jump(int index,double time,bool wait=false){
        if(!motion::options.launch||index<0||index>=count())return;
        bounce=index;launched=time;again=wait?4:0;
    }
    // Resolve a continuous position between the current magnified icon centres.
    float pointer(int j,float along)const{
        if(j<0)return -1;
        Box b=hits[j];
        float length=prefs.side?b.h:b.w;
        float center=(prefs.side?b.y:b.x)+length*.5f;
        return j+clamp((along-center)/max(1.f,length),-.5f,.5f);
    }
    void moved(int oldIndex,int newIndex){
        if(!motion::options.dock)return;
        int dir=newIndex>oldIndex?1:-1;
        for(int i=oldIndex;i!=newIndex;i+=dir)if(order[i+dir]>=0)shift[order[i+dir]].value+=dir;
        if(order[oldIndex]>=0)shift[order[oldIndex]].value+=oldIndex-newIndex;
    }
    bool advance(double time){
        const auto& opts=motion::options;
        float dt=last?float(max(0.,time-last))/opts.duration(1000):1.f/120;
        last=time;
        if(!opts.dock)appear.snap(1);
        bool active=appear.active(time);
        for(int j=0;j<mostIcons;j++){
            float dist=abs(float(j)-focus);
            float target=j<count()&&order[j]>=0&&prefs.zoom&&hover>=0&&dist<2.85f?.5f+.5f*cosf(3.141593f*dist/2.85f):0.f;
            if(opts.dock){
                active|=magnify[j].step(target,dt,32,18);
                active|=shift[j].step(0,dt,23,13);
                active|=press[j].step(pressed==j?1.f:0.f,dt,39,19);
            }else{
                magnify[j].snap(target);shift[j].snap();press[j].snap();
            }
            zoom[j]=clamp(magnify[j].value,0.f,1.045f);
        }
        bump=0;
        if(bounce>=0){
            float p=motion::unit((time-launched)/opts.duration(650));
            if(p>=1&&again>0&&bounce<count()&&!running[max(0,order[bounce])]){again--;launched=time;active=true;}
            else if(!opts.launch||p>=1)bounce=-1;
            else{
                // Three progressively shorter flights, with a parabolic arc between landings.
                float t=p<.55f?p/.55f:p<.84f?(p-.55f)/.29f:(p-.84f)/.16f;
                bump=4*t*(1-t)*(p<.55f?.60f:p<.84f?.19f:.05f);
                active=true;
            }
        }
        return active;
    }
    void fit(int width,int height,int bottom,float dpi){
        bottom=clamp(bottom,1,height);
        float top=prefs.panel?barHeight()*dpi:0;
        float len=prefs.side?max(1.f,bottom-top-40*dpi):width;
        float places=0;
        for(int id:order)places+=id<0?groupWidth:1;
        // By itself the dock grows with the height of the screen, as it would look on a usual one.
        base56=prefs.iconSize?float(prefs.iconSize):56*clamp(height/dpi/1080,screen::second?.75f:1.f,1.6f);
        unit=min(dpi,len/(base56*1780/56*places/int(Count)));
        size=base56*unit;pinPixels=size>88?256:128;
        gap=size*.306f;
        float pad=size*.30f,body=size+2*pad;
        float span=(size+gap)*places+2*pad;
        int along=int(ceil(span+size*2.05f)),across=int(ceil(body+size*1.42f+8*dpi));
        w=prefs.side?across:along; h=prefs.side?along:across;
        x=prefs.side?(prefs.side==1?width-w:0):(width-w)/2;
        y=prefs.side?(bottom+int(top)-h)/2:bottom-h;
        float edge=8*dpi;
        if(prefs.side)base={prefs.side==1?w-edge-body:edge,(h-span)/2,body,span};
        else base={(w-span)/2,h-body-edge,span,body};
        offset=pad;
        reset();
    }
    bool atEdge(POINT pt,int screenWidth,int screenHeight,int bottom,bool visible)const{
        if(pt.x<0||pt.y<0||pt.x>=screenWidth||pt.y>=screenHeight)return false;
        // The window reaches far above the dock for jumping icons. Count only the dock and a magnified icon.
        float reach=visible?(prefs.side==1?w-base.x:prefs.side?base.x+base.w:h-base.y)+size*.3f:9;
        if(prefs.side){
            int distance=prefs.side==1?screenWidth-pt.x:pt.x;
            return pt.y>=y&&pt.y<y+h&&distance<=reach;
        }
        return pt.x>=x&&pt.x<x+w&&pt.y>=bottom-reach&&
               (pt.y<=bottom||pt.y>=screenHeight-9||visible);
    }
    int hit(float a,float b) const{
        for(int n=0;n<count();n++)if(hits[n].has(a,b))return n;
        return -1;
    }
    void draw(Canvas& c,double time=motion::now()){
        float extra=0;
        for(int j=0;j<count();j++)extra+=zoom[j]*size*.43f;
        Box b=base;
        if(!prefs.side){b.x-=extra/2;b.w+=extra;}
        else {b.y-=extra/2;b.h+=extra;}
        glass(c,b,size*.48f,base);
        float p=(prefs.side?b.y:b.x)+offset;
        for(int j=0;j<count();j++){
            if(order[j]<0){
                float step=(size+gap)*groupWidth,m=p+(step-gap)/2;
                Color tint=prefs.dark?white:0x202636;
                if(!prefs.side)c.line(m,b.y+offset,m,b.y+b.h-offset,1.2,tint,.35);
                else c.line(b.x+offset,m,b.x+b.w-offset,m,1.2,tint,.35);
                hits[j]=prefs.side?Box{b.x,p-gap/2,b.w,step}:Box{p-gap/2,b.y,step,b.h};
                p+=step;continue;
            }
            if(j==leftEnd())p+=gap; // the bin stands a little apart
            float d=size*(1+.43f*zoom[j]),lift=j==bounce?size*bump:0;
            float x=prefs.side?(prefs.side==1?b.x+b.w-offset-d-lift:b.x+offset+lift):p;
            float y=prefs.side?p:b.y+b.h-offset-d-lift;
            if(!prefs.side)hits[j]={x-gap/2,y-gap/2,d+gap,b.y+b.h-y+gap/2};
            else hits[j]={min(x,b.x),y-gap/2,max(b.x+b.w,x+d)-min(x,b.x),d+gap};
            float displacement=shift[order[j]].value*(size+gap);
            if(prefs.side)y+=displacement;else x+=displacement;
            float reveal=motion::pop((appear.progress(time)-.34f*j/max(1,count()-1))/.66f);
            float sz=d*(.58f+.42f*reveal)*(1-.12f*press[j].value);
            float raise=(1-reveal)*size*.46f;
            if(zoom[j]>.045f){
                float rad=size*.78f;
                c.glow(x+d*.5f,y+d*.5f,rad,rad,white,.22f*zoom[j]);
            }
            dockIcon(c,order[j],x+(d-sz)*.5f+(prefs.side==1?raise:prefs.side==2?-raise:0),
                y+(d-sz)*.5f+(prefs.side?0:raise),sz,lround(size));
            float dotX=prefs.side?(prefs.side==1?b.x+b.w-offset*.41f:b.x+offset*.41f):x+d/2;
            float dotY=prefs.side?y+d/2:b.y+b.h-offset*.41f;
            if(running[order[j]]){
                float radius=max(1.65f,size*.045f);
                c.dot(dotX,dotY,radius+.9f,0,prefs.glass?.38f:.15f);
                c.dot(dotX,dotY,radius,prefs.dark||prefs.glass?white:0x121418);
            }
            if(int n=badges[order[j]];n>0){
                wstring label=n>99?L"99+":to_wstring(n);
                float bh=d*.36f,bw=max(bh,bh*(.45f+.33f*label.size())),bx=x+d-bw*.72f,by=y-bh*.22f;
                c.box({bx,by+1,bw,bh},bh/2,0,.22f);c.box({bx,by,bw,bh},bh/2,0xff3b30);
                c.text(label,{bx-2,by-.5f,bw+4,bh},bh*.68f,white,600,1);
            }
            if(order[j]==Downloads&&transfer.shown()&&prefs.on[SeeDownloads]){
                float bh=d*.27f,by=y+d*.76f;
                c.box({x-d*.06f,by,d*1.12f,bh},bh/2,0x101420,.86f);
                c.text(amount(transfer.size),{x-d*.06f,by-.5f,d*1.12f,bh},bh*.72f,white,650,1);
            }
            p+=d+gap;
        }
    }
};
static DockLayout layout;

static void brand(Canvas& c,float x,float y,float scale,Color color){
    Transform t(c,at(x,y,scale));
    c.path({2,17},[](auto s){s->AddBezier({{7,17},{7,3},{11,3}});
        s->AddBezier({{14,3},{13,12},{20,15}});s->AddLine({16,18});
        s->AddBezier({{12,16},{12,11},{10,10}});
        s->AddBezier({{9,12},{8,19},{2,17}});},color);
    c.dot(18,4,2.5,color);
}
static void topBar(Canvas& c,float width){
    barAreas.clear();
    float margin=barMargin(width);
    width-=2*margin;
    Transform inset(c,at(margin,barTop()));
    auto wide=[](const wstring& s,float usual,int weight,float gap){return language()==Ru?usual:Canvas::textWidth(s,15,weight)+gap;};
    float nameW=clamp(wide(activeName,10.f*activeName.size()+20,700,26),78.f,min(192.f,width-518.f));
    // Menus that do not fit are dropped from the end, so the capsule keeps its place.
    float limit=!barFlat()?width*.5f-(notesApp?48:92):min(width-400,width*.5f+100),x=52+nameW;
    struct Title {int id;const wchar_t* name;float x,w;};
    vector<Title> titles;
    auto menu=[&](int id,const wchar_t* title,float w){
        w=wide(title,w,500,24);
        if(x+w>=limit){limit=0;return;}
        titles.push_back({id,title,x,w});x+=w;
    };
    if(ownApp&&width>950){
        menu(2,ru(L"Файл"),62);
        if(notesApp){menu(12,ru(L"Правка"),76);menu(13,ru(L"Формат"),78);}
        menu(3,ru(L"Вид"),52);
    }
    if(ownApp||explorerFront)menu(20,ru(L"Переход"),92);
    menu(4,ru(L"Окно"),62);menu(5,ru(L"Справка"),82);
    SYSTEM_POWER_STATUS status{};
    bool battery=GetSystemPowerStatus(&status)&&status.BatteryFlag!=128&&status.BatteryLifePercent<=100;
    // The right side, from the edge inwards. The extras come only while the capsule keeps its room.
    const wstring date=dateText()+L"   "+clockText();
    vector<pair<int,float>> icons{{6,wide(date,192,600,20)},{7,38}};
    if(!barRecord.empty())icons.push_back({21,72});
    if(prefs.on[BarSearch])icons.push_back({8,38});
    if(barTrack)icons.push_back({19,38});
    if(prefs.on[BarSound])icons.push_back({9,38});
    if(prefs.on[BarNet]&&!barFolded)icons.push_back({10,38});
    if(battery)icons.push_back({11,42});
    float used=10;for(auto& i:icons)used+=i.second;
    auto fits=[&](float w){if(width-used-w<width/2+110)return false;used+=w;return true;};
    if(battery&&prefs.on[BarPercent]&&fits(38))icons.back().second=80;
    wstring there;
    if(prefs.on[BarZone]&&prefs.zone[0]>=0&&!barFolded){
        SYSTEMTIME utc;GetSystemTime(&utc);auto& city=zones::cities[prefs.zone[0]];
        // A long name is cut to three letters when the bar is short.
        for(wstring name:{wstring(city.name),wstring(city.name).substr(0,3)}){
            there=name+L" "+zones::clock(city,utc);
            float w=Canvas::textWidth(there,15,600)+16;
            if(fits(w)){icons.push_back({17,w});break;}
        }
    }
    if(prefs.on[BarTray]&&!screen::second&&!barFolded&&fits(30))icons.push_back({22,30});
    if(prefs.on[BarBlue]&&bluetoothHere&&!barFolded&&fits(34))icons.push_back({16,34});
    if(prefs.on[BarLang]&&!barLanguage.empty()&&!barFolded&&fits(38))icons.push_back({14,38});
    if(prefs.on[BarLoad]&&!barFolded&&fits(36))icons.push_back({15,36});
    if(fits(30))icons.push_back({18,30});
    auto pill=[&](float left,float w){
        c.shadow({left,0,w,32},16,.24f);
        if(prefs.bar==3&&prefs.glass){glassPlate(c,{left,0,w,32},16,barGlass);return;}
        c.grad({left,0,w,32},16,0x17171b,0x020204,.995,.99);
        c.box({left,0,w,32},16,white,.19f,1);
    };
    if(!prefs.bar)pill(0,width);
    else if(prefs.bar==3){
        pill(0,x+8);pill(width-used-8,used+8);
    }else if(prefs.bar==1)c.box({0,0,width,32},0,0x050507);
    else c.box({0,0,width,32},0,white,.0045f); // clear, but it still takes the clicks
    auto zone=[&](float x,float w,int id){
        Box b{x,0,w,32};barAreas.push_back({{x+margin,barTop(),w,32},id});
        float glow=barGlow[id].value(motion::now());
        if(glow>0)c.box({x+2*(1-glow),2,w-4*(1-glow),28},6,white,.23*glow);
        return b;
    };
    // The clear bar has nothing of its own behind the letters, so over a bright place they turn dark.
    auto toneAt=[&](Box b){return prefs.bar==2&&lightUnder(c,b)>.62f?Color(0x15161c):Color(white);};
    auto label=[&](Box b,const wstring& s,int weight=500){
        if(Color fg=toneAt(b);fg!=white){c.text(s,b,15,fg,weight,1);return;}
        c.text(s,{b.x,b.y+1,b.w,b.h},15,0,weight,1,.42);c.text(s,{b.x+.6f,b.y+.4f,b.w,b.h},15,0,weight,1,.25);c.text(s,b,15,white,weight,1);};
    barLogo(c,19,5,prefs.logo,toneAt(zone(8,43,0)));
    label(zone(52,nameW,1),activeName,700);
    for(auto& t:titles)label(zone(t.x,t.w,t.id),t.name);
    float end=width-10;
    for(auto [id,w]:icons){
        end-=w;Box b=zone(end,w,id);const Color fg=toneAt(b);
        if(id==6)label(b,date,600);
        else if(id==7){
            c.box({end+10,8,18,7},3.5,fg);c.dot(end+14,11.5,2.4,fg==white?0x4a4651:white);
            c.box({end+10,17,18,7},3.5,fg,.96,1.4);c.dot(end+24,20.5,2.1,fg);
        }else if(id==8)c.sym(0xE721,b,16,fg);
        else if(id==9)c.sym(0xE767,b,17,fg);
        else if(id==10)c.sym(0xE701,b,17,fg);
        else if(id==11){
            float x=end+w-42;int level=status.BatteryLifePercent;
            if(w>42)c.text(to_wstring(level)+L"%",{end+2,0,w-39,32},13,fg,600,2);
            c.box({x+7,10,24,12},3,fg,.9,1);
            c.box({x+9,12,level*.2f,8},1.5,level<=20&&status.ACLineStatus!=1?0xff5b52:fg);
            c.line(x+33,14,x+33,18,2,fg);
        }else if(id==14)c.text(barLanguage,b,14,fg,600,1);
        else if(id==15)for(int j=0;j<2;j++){
            // Processor and memory.
            float x=end+9+j*10,h=14.f*(j?load.ram:load.cpu)/100;
            c.box({x+.5f,8.5f,7,15},2,fg,.7f,1);
            c.box({x+1.5f,23-h,5,h},1,(j?load.ram:load.cpu)>=88?0xffaa39:fg);
        }else if(id==16)c.sym(0xE702,b,16,fg);
        else if(id==22)c.sym(0xe70d,b,11,fg);
        else if(id==18)c.text(barFolded?L"»":L"«",{b.x,b.y-1.5f,b.w,b.h},19,fg,500,1);
        else if(id==21){c.dot(b.x+14,16,5,0xff3b30);c.text(barRecord,{b.x+24,0,44,32},13.5f,fg,600);}
        else if(id==19)c.sym(0xe768,b,14,fg),c.dot(b.x+b.w/2,16,10.5f,fg,1,1.4f);
        else if(id==17)label(b,there,600);
    }
}
static int barHit(float x,float y){
    for(auto& [b,id]:barAreas)if(b.has(x,y))return id;
    return -1;
}

static void monthView(Canvas& c){
    const wchar_t* titles[]={L"",ru(L"ЯНВАРЬ"),ru(L"ФЕВРАЛЬ"),ru(L"МАРТ"),ru(L"АПРЕЛЬ"),ru(L"МАЙ"),ru(L"ИЮНЬ"),
        ru(L"ИЮЛЬ"),ru(L"АВГУСТ"),ru(L"СЕНТЯБРЬ"),ru(L"ОКТЯБРЬ"),ru(L"НОЯБРЬ"),ru(L"ДЕКАБРЬ")};
    int n=today.wMonth,y=today.wYear;
    int count[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    if(y%4==0&&(y%100!=0||y%400==0))count[2]++;
    int start=(today.wDayOfWeek-today.wDay+35)%7;
    Color fg=prefs.dark?white:ink;
    c.grad({0,0,180,180},29,prefs.dark?0x373945:white,prefs.dark?0x1c1e28:0xf0f3fa,.99,.98,true);
    c.text(titles[n],{19,13,145,25},12,0xff453a,700);
    for(int j=0;j<7;j++){
        c.text(dayLetter((j+1)%7),{13.f+22*j,37,22,19},11,fg,600,1,.5);
    }
    float step=(start+count[n]>35?18.f:21.8f);
    for(int i=1;i<=count[n];i++){
        int p=i+start-1;float x=13+p%7*22,y=56+p/7*step;
        if(i==today.wDay)c.dot(x+11,y+step/2+1,step*.51f,0xff443e);
        c.text(to_wstring(i),{x,y,22,step},11.5f,i==today.wDay?white:fg,650,1,
               p%7>4&&i!=today.wDay?.55f:1.f);
    }
}
static void dayClock(Canvas& c){
    int hour=today.wHour;
    bool night=hour<6||hour>=20;
    bool dusk=(hour>=16&&hour<20)||(hour>=6&&hour<9);
    c.clipped({0,0,180,180},29,[&]{
        c.grad({0,0,180,180},0,night?0x101632:dusk?0x392b69:0x0f58ae,night?0x4460ad:dusk?0xff9670:0x7bddf2);
        float sun=night?94:112-26*sinf((hour-6)*3.14159f/14);
        if(night){
            for(int i=0;i<27;i++)c.dot(7+(i*47)%164,6+(i*79)%110,i%4?.62f:1.1f,white,.6f);
            c.glow(132,sun,42,42,0xbbddff,.35f);
            c.path({135,sun-14},[&](auto s){
                s->AddBezier({{112,sun-9},{119,sun+20},{139,sun+13}});
                s->AddBezier({{143,sun+12},{147,sun+7},{147,sun+3}});
                s->AddBezier({{136,sun+10},{126,sun-4},{135,sun-14}});
            },0xfff7d6);
        }else{
            c.glow(133,sun,62,62,0xffcf6b,.8);c.dot(133,sun,14,0xfff1bb);
        }
        c.poly({{0,120},{27,108},{50,112},{73,94},{89,107},{97,105},{122,120},{160,98},{182,101},{182,181},{0,181}},night?0x232f55:0x3a4475,.72);
        c.poly({{0,103},{33,119},{67,126},{94,120},{107,126},{148,115},{181,121},{181,181},{0,181}},0x212e52,.9);
        c.path({0,118},[](auto s){s->AddBezier({{70,146},{82,149},{181,124}});s->AddLine({181,181});s->AddLine({0,181});},0x101d37,.86);
    });
    c.text(ru(L"Местное время"),{17,11,152,29},14,white,550);
    c.text(clockText(),{14,28,156,64},44,white,500);
    const wchar_t* wd[]={ru(L"Воскресенье"),ru(L"Понедельник"),ru(L"Вторник"),ru(L"Среда"),ru(L"Четверг"),ru(L"Пятница"),ru(L"Суббота")};
    c.text(wd[today.wDayOfWeek],{18,136,145,29},15,white,600);
}
static void artwork(Canvas& c){
    ID2D1RoundedRectangleGeometry* clip=nullptr;
    check(gfx->CreateRoundedRectangleGeometry(D2D1::RoundedRect({0,0,378,180},29,29),&clip));
    c.rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(),clip),nullptr);
    if(prefs.art)c.photo({0,0,378,180},prefs.art==4?int(Canvas::ownArt):landscapes[prefs.art-1]);
    else{
        c.grad({0,0,378,180},0,0x7c12bb,0x26015d,1,1,true);
        c.glow(221,124,120,104,0xff739e,.9f);
        c.glow(261,53,121,147,0x7332e4,.8f);
        auto wave=[&](float y,Point a,Point b,Point d,Color color,float alpha){
            c.path({-1,y},[&](auto s){s->AddBezier({a,b,d});s->AddLine({379,181});s->AddLine({-1,181});},color,alpha);};
        wave(-15,{116,-25},{120,148},{379,134},0x7017b0,.40);
        wave(14,{119,19},{130,169},{379,157},0x45188b,.66);
        wave(48,{150,75},{129,187},{379,175},0x2d0865,.86);
        wave(98,{90,115},{137,206},{379,187},0x1a004c,.88);
        wave(133,{104,163},{86,200},{379,198},0x110035,.9);
    }
    c.rt->PopLayer();drop(clip);
}
#include "gadgets.h"
static float widgetGrow(int i){constexpr float grow[]={.75f,1,1.3f,1.7f};return grow[prefs.widgetSize[i]];}
// The clock made of figures alone has no card behind it.
static bool bareWidget(int i){return i==ClockW&&prefs.clockFace==1;}
static int artCount(){return prefs.art==4||exists(Canvas::ownPath(Canvas::ownArt))?5:4;}
static void widget(Canvas& c,int i){
    Box b{0,0,widgetWide[i]?378.f:180.f,180};
    if(!bareWidget(i))c.shadow(b,29,.22);
    if(i==0)monthView(c);
    if(i==1){if(meteo::city.empty())dayClock(c);else meteo::paint(c);}
    if(i==2)artwork(c);
    if(i>2)gadget(c,i);
    if(!bareWidget(i))c.box({.5f,.5f,b.w-1,b.h-1},28.5f,white,.29,1);
    if(i==2){
        const int n=artCount();
        c.box({182-n*5.f,156,14+n*10.f,17},8.5,0x141522,.46);
        for(int j=0;j<n;j++)c.dot(194-n*5+j*10,164.5f,j==prefs.art?3:2,white,j==prefs.art?1:.52f);
    }
}
// Where the widgets stand, in screen pixels, with 12 units around each for the shadow.
// A draft: the settings page and the editor on the desktop change it, "Сохранить" applies it.
struct WidgetPlan {
    int sw=1920,sh=1080,top=46,bottom=1080,x[WidgetKinds]{6,204,6},y[WidgetKinds]{53,53,251},held=-1;
    float k=1,gripX=0,gripY=0;
    bool changed=false;
    int w(int i)const{return int(ceil((widgetWide[i]?402:204)*k*widgetGrow(i)));}
    int h(int i)const{return int(ceil(204*k*widgetGrow(i)));}
    // Sticks to the screen margins, the middle and the edges of the other widgets.
    static float stick(float pos,float reach,const vector<float>& lines){
        float best=pos,gap=reach;
        for(float l:lines)if(abs(l-pos)<gap){gap=abs(l-pos);best=l;}
        return best;
    }
    void move(int i,float px,float py){
        float g=k*widgetGrow(i),pad=12*g,edge=18*k,vw=(widgetWide[i]?378:180)*g,vh=180*g;
        vector<float> across{edge,sw-edge-vw,(sw-vw)/2},down{top+19*k,bottom-edge-vh};
        for(int j=0;j<WidgetKinds;j++)if(j!=i&&widgetShown(j)){
            float o=k*widgetGrow(j),l=x[j]+12*o,t=y[j]+12*o,r=l+(widgetWide[j]?378:180)*o,b=t+180*o;
            for(float v:{l,r-vw,r+edge,l-edge-vw})across.push_back(v);
            for(float v:{t,b-vh,b+edge,t-edge-vh})down.push_back(v);
        }
        x[i]=clamp(int(lround(stick(px+pad,9*k,across)-pad)),0,max(1,sw-w(i)));
        y[i]=clamp(int(lround(stick(py+pad,9*k,down)-pad)),top,top+max(1,bottom-top-h(i)));
    }
};
static WidgetPlan plan;
// The editor on the desktop: a dimmed screen with three buttons, the widgets lie above it.
struct ArrangePanel {
    int hot=-1;
    static Box button(int i,float w,float h){return {w/2-272+i*184,h-142,176,40};}
    static int hit(float x,float y,float w,float h){
        for(int i=0;i<3;i++)if(button(i,w,h).has(x,y))return i;
        return -1;
    }
    void draw(Canvas& c,float w,float h)const{
        c.box({0,0,w,h},0,0x0b0c14,.56f);
        Box b{w/2-296,h-228,592,146};
        c.shadow(b,28,.5f);c.grad(b,28,0x353644,0x1a1b25,.98f,.97f);c.box(b,28,white,.2f,1);
        c.text(ru(L"Перетащите виджеты куда удобно"),{b.x,b.y+12,b.w,30},18,white,650,1);
        c.text(ru(L"Они прилипают к краям экрана и друг к другу. Enter сохраняет, Esc отменяет."),{b.x,b.y+42,b.w,24},13,0xc1c6d4,450,1);
        const wchar_t* names[]={ru(L"Сохранить"),ru(L"Сбросить"),ru(L"Отмена")};
        for(int i=0;i<3;i++){
            Box p=button(i,w,h);
            c.box(p,13,i?white:accentColor(),i?.11f:1);if(hot==i)c.box(p,13,white,.14f);
            c.box(p,13,white,.12f,1);c.text(names[i],p,14.5f,white,600,1);
        }
    }
};
static ArrangePanel arrangePanel;
static void screensaver(Canvas& c,float w,float h,const wstring& who){
    c.photo({0,0,w,h},landscapes[wallNow()],dayMinute());
    c.grad({0,0,w,h},0,0x11182c,0x0b0c18,.10f,.52f);
    float s=min(w/1200,h/800);
    c.text(dateText(),{0,h*.048f,w,40*s},26*s,white,600,1,.89);
    c.text(clockText(),{0,h*.07f,w,143*s},115*s,white,650,1,.82);
    if(!meteo::city.empty()&&meteo::current.code>=0)
        c.text(to_wstring(meteo::current.degree)+L"°   "+meteo::words(meteo::current.code)+L"   "+meteo::city,
            {0,h*.07f+146*s,w,30*s},17*s,white,550,1,.9f);
    c.dot(w/2,h-238*s,31*s,white,.9);
    c.dot(w/2,h-238*s,29*s,accentColor());
    c.text(who.substr(0,1),{w/2-30*s,h-268*s,60*s,59*s},27*s,white,600,1);
    c.text(who,{0,h-201*s,w,27*s},17*s,white,600,1);
    c.text(ru(L"Нажмите в любом месте, чтобы вернуться"),{0,h-42*s,w,24*s},12*s,white,400,1,.78);
}
