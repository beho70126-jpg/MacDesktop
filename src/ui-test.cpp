#include "common.h"
#include <map>
#include <random>
#include <filesystem>
#include <algorithm>
#include <cassert>
#include <utility>
using namespace std;
static std::map<HWND,POINT> atWin;
static std::map<HWND,bool> visibleWin;
static POINT mouse{-99,-99};
static BOOL WINAPI cursor(LPPOINT q){*q=mouse;return true;}
static BOOL WINAPI visibility(HWND h){return visibleWin[h];}
static BOOL WINAPI shown(HWND h,int v){visibleWin[h]=v!=SW_HIDE;return true;}
static BOOL WINAPI moved(HWND w,HWND,int,int,int,int,UINT){return true;}
static BOOL WINAPI fakeULW(HWND w,HDC,POINT* pos,SIZE*,HDC,POINT*,COLORREF,BLENDFUNCTION*,DWORD){atWin[w]=*pos;return true;}
static BOOL WINAPI menuPower(LPSYSTEM_POWER_STATUS p){p->BatteryFlag=0;p->BatteryLifePercent=80;return true;}
static BOOL WINAPI ignoreInvalidate(HWND,const RECT*,BOOL){return true;}
static UINT_PTR WINAPI setTestTimer(HWND,UINT_PTR,UINT,TIMERPROC){return 1;}
static BOOL WINAPI killTestTimer(HWND,UINT_PTR){return true;}
static BOOL WINAPI noTrack(LPTRACKMOUSEEVENT){return true;}
static HWND capture;
static HWND WINAPI noCapture(HWND h){return exchange(capture,h);}
static HWND WINAPI testCapture(){return capture;}
static BOOL WINAPI endCapture(){capture=nullptr;return TRUE;}
#define GetCapture testCapture
#define ReleaseCapture endCapture
static int launchedItems=0;
static HINSTANCE WINAPI noLaunch(HWND,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR,INT){launchedItems++;return (HINSTANCE)(INT_PTR)44;}
#define ShowWindow shown
#define IsWindowVisible visibility
#define SetWindowPos moved
#define UpdateLayeredWindow fakeULW
#define GetCursorPos cursor
#define ClientToScreen(h,pt) (FALSE)
#define GetSystemPowerStatus menuPower
#define InvalidateRect ignoreInvalidate
#define SetTimer setTestTimer
#define KillTimer killTestTimer
#define TrackMouseEvent noTrack
#define SetCapture noCapture
#define ShellExecuteW noLaunch
#define LOCAL_TEST
#include "ui.cpp"
int startup(){return 0;}
bool setStartup(bool){return false;}
void manage(int){}
int earlyStart(){return 0;}
wstring install(const wstring&,bool,bool){return L"";}wstring uninstall(){return L"";}wstring startedFrom(bool){return L"";}bool sameBuild(const wstring&,const wstring&){return true;}
static void regression(){
    defaultOrder();GetLocalTime(&today);prefs.autoHide=true;sw=1920;sh=usableBottom=1080;
    dock=(HWND)3;settings=(HWND)4;bar=(HWND)5;clockWindow=(HWND)6;tip=(HWND)7;
    ready=true;
    for(int i=0;i<3;i++)widgets[i]=(HWND)(INT_PTR)(8+i);
    for(int side:{0,1,2}){
        prefs.side=side;layout.fit(sw,sh,usableBottom,1);
        dockLayer.set(dock,layout.x,layout.y,layout.w,layout.h);
        dockLayer.dx=prefs.side==1?layout.w*.69f:prefs.side==2?-layout.w*.69f:0;
        dockLayer.dy=prefs.side?0:layout.h*.69f;
        mouse=side==0?POINT{sw/2,sh-1}:side==1?POINT{sw-1,sh/2}:POINT{0,sh/2};
        dockLayer.cancel();hideAfter=holdDock=0;revealDock();
        dockLayer.reveal.start=motion::now()-96;
        dockLayer.present(motion::now());
        auto a=atWin[dock];mouse={sw/2,sh/2};hideAfter=0;revealDock();
        auto b=atWin[dock];assert(abs(b.x-a.x)+abs(b.y-a.y)<=3);
        printf("reversal side=%d, position [%ld,%ld] => [%ld,%ld] displacement %ldpx\n",side,a.x,a.y,b.x,b.y,abs(b.x-a.x)+abs(b.y-a.y));
    }
    prefs.side=0;usableBottom=1032;layout.fit(sw,sh,usableBottom,1);
    dockLayer.cancel();hideAfter=holdDock=0;
    mouse={960,1079};revealDock();assert(dockLayer.wanted);
    printf("autoHide at actual bottom when native taskbar visible: wanted=%d\n",int(dockLayer.wanted));
    mouse={960,1027};revealDock();
    printf("autoHide at y1027 when native taskbar visible: wanted=%d\n",int(dockLayer.wanted));
    mouse={960,1079};hideAfter=0;revealDock();
    printf("autoHide staging, went off workarea down: wanted=%d\n",int(dockLayer.wanted));
    Canvas b(760,32);activeName=L"Very Long Active Process";ownApp=false;
    b.begin();topBar(b,760);b.end();
    printf("TopBar separate process long name on 760 logical width + battery: battery center id=%d (expect 11)\n",barHit(385,16));
    assert(barHit(385,16)==11);
    for(auto& [q,k]:barAreas)printf(" id %d x[%.0f,%.0f)\n",k,q.x,q.x+q.w);
    for(float dpi:{1.f,1.5f,2.f}){
        prefs.side=1;
        layout.fit(1920,1080,1080-int(48*dpi),dpi);
        Canvas c(layout.w,layout.h);
        c.begin();layout.draw(c);c.end();
        auto bin=layout.hits[Bin];float top=layout.y+bin.y,bottom=top+bin.h;
        assert(bottom<=1080-48*dpi);
        printf("native taskbar visible RIGHT dpi %.1f bin y=[%.1f,%.1f) taskbar begins y=%.1f visible fraction=%.2f\n",dpi,top,bottom,1080-48*dpi,(1080-48*dpi-top)/(bottom-top));
    }
    auto& u=spaceUI;
    u.folders=vector<wstring>(7,root);u.tabs.emplace_back(root);u.page=Manager;
    u.entries={{L"alpha",false},{L"beta",false}};
    u.filter=L"beta";
    Canvas c(1060,640);
    c.begin();u.paint(c,1060,640);c.end();
    u.folderAction(u.hit(244,122),false);
    workspaceProc(settings,WM_KEYDOWN,VK_ESCAPE,0);
    assert(u.chosen==-1&&u.filter.empty());
    printf("Single click file under search then Esc: selected=%d focus=%d filter-size=%d result visible=%d\n",u.chosen,u.focus,int(u.filter.size()),visibleWin[settings]);
    u.entries={{L"alpha",false},{L"beta",false}};u.filter.clear();u.focus=-1;u.chosen=0;u.page=Manager;
    workspaceProc(settings,WM_KEYDOWN,'F',0);u.focus=23;
    workspaceProc(settings,WM_KEYDOWN,VK_RETURN,0);
    assert(!launchedItems);
    printf("Enter in search with old selection silently launches=%d\n",launchedItems);

    u.entries.clear();u.filter.clear();u.rebuild=true;u.list=true;
    for(int i=0;i<101;i++)u.entries.push_back({L"test"+to_wstring(i),false});
    c.begin();u.paint(c,1060,640);c.end();
    assert(u.maxScroll>60);
    u.wheel(-60);assert(u.scroll==0);
    u.wheel(-60);assert(u.scroll==3);
    c.begin();u.paint(c,1060,640,u.scrollY.start+u.scrollY.span*.5);c.end();
    assert(u.hit(280,80)==330);
    u.selectFile(VK_END);assert(u.chosen==100&&u.scroll==u.maxScroll);
    u.folderAction(45,false);assert(!u.canOpenChosen());
    c.begin();u.paint(c,1060,640);c.end();
    assert(u.canOpenChosen()&&u.scroll>0&&u.chosen==100);
    u.folderAction(45,false);c.begin();u.paint(c,1060,640);c.end();assert(u.canOpenChosen());
    u.wheel(120);assert(!u.canOpenChosen()&&u.chosen==-1);
    u.selectFile(VK_HOME);assert(u.chosen==0&&u.scroll==0);
    u.filter=L"test9";u.selectFile(VK_END);assert(u.chosen==99);
    u.selectFile(VK_UP);assert(u.chosen==98);
    puts("PASS high-resolution wheel, tab hit during a glide and filtered navigation");
    motion::options={};
    for(int trial=0;trial<350;trial++){
        prefs.side=trial%3; prefs.iconSize=trial%2?42+trial%60:0;prefs.autoHide=trial%5;
        motion::options.speed=trial%3;motion::options.limit=60<<(trial%3);
        prefs.capsule=trial%3;prefs.accent=trial%6;prefs.art=trial%4;prefs.backdrop=trial%3;prefs.bar=trial%4;prefs.wall=trial%2;
        prefs.solo=trial%2;prefs.islandFull=trial%3==0;prefs.satellite=trial%5!=0;prefs.widgetOn[1]=trial%2;
        prefs.widgetX[0]=trial;prefs.widgetY[2]=10000-trial;
        const Pref plainPrefs;
        for(int i=0;i<FlagCount;i++)prefs.on[i]=(trial+i)%3==0;
        prefs.save();prefs={};motion::options={};prefs.load();
        for(int i=0;i<FlagCount;i++)assert(prefs.on[i]==((trial+i)%3==0));
        assert(is_permutation(begin(prefs.tile),end(prefs.tile),begin(plainPrefs.tile)));
        rotate(begin(prefs.tile),begin(prefs.tile)+trial%5,end(prefs.tile));prefs.zone[0]=trial%zones::count;prefs.logo=trial%6;
        auto same=prefs;prefs.save();prefs={};prefs.load();
        assert(equal(begin(prefs.tile),end(prefs.tile),begin(same.tile))&&prefs.zone[0]==same.zone[0]&&prefs.zones()==1&&prefs.logo==same.logo);
        assert(prefs.capsule==trial%3&&prefs.accent==trial%6&&prefs.art==trial%4&&prefs.backdrop==trial%3&&prefs.bar==trial%4&&prefs.wall==bool(trial%2));
        assert(prefs.solo==bool(trial%2)&&prefs.islandFull==(trial%3==0)&&prefs.satellite==(trial%5!=0)&&
               prefs.widgetOn[0]&&prefs.widgetOn[1]==bool(trial%2));
        assert(prefs.widgetX[0]==trial&&prefs.widgetY[2]==10000-trial&&prefs.widgetX[1]==-1);
        if(prefs.side!=trial%3||prefs.iconSize!=(trial%2?42+trial%60:0)||prefs.autoHide!=bool(trial%5)||motion::options.speed!=trial%3||motion::options.limit!=(60<<(trial%3))){
           printf("FAIL INI roundtrip #%d side=%d icon=%d autoHide=%d speed=%d limit=%d\n",trial,prefs.side,prefs.iconSize,prefs.autoHide,motion::options.speed,motion::options.limit);
           abort();
        }
        if(trial==349)puts("PASS 350 INI cycles");
    }
    {
        // The stack: only one of its widgets is on show, all of them stand on one place.
        const auto kept=prefs;prefs=Pref{};assert(!prefs.on[StackCards]&&prefs.on[QuietCards]&&prefs.on[GlassLight]);
        assert(widgetShown(MonthW)&&widgetShown(WeatherW)&&!inStack(MonthW));
        prefs.on[StackCards]=true;assert(stackTop()==MonthW&&widgetShown(MonthW)&&!widgetShown(WeatherW)&&widgetShown(ArtW));
        const auto one=savedSpot(MonthW),other=savedSpot(WeatherW);assert(one.x==other.x&&one.y==other.y);
        switchStack(ArtW);assert(stackTop()==ArtW&&!widgetShown(MonthW)&&stackStep(ArtW,1)==MonthW&&stackStep(MonthW,-1)==ArtW);
        prefs.stackX=10000;const auto a=savedSpot(MonthW),b=savedSpot(ArtW);assert(a.x==b.x&&a.x+402*widgetScale<=sw+1); // the wide one fits as well
        prefs.save();prefs=Pref{};prefs.load();assert(prefs.on[StackCards]&&prefs.stack==7&&prefs.stackTop==ArtW&&prefs.stackX==10000&&prefs.stackY==-1);
        prefs.widgetOn[ArtW]=false;assert(stackTop()==MonthW); // switched off: the next one takes over
        prefs.widgetOn[ArtW]=true;switchStack(ArtW);assert(!inStack(ArtW)&&widgetShown(ArtW)&&stackTop()==MonthW);
        prefs.stack=0;assert(stackTop()==-1&&widgetShown(MonthW));prefs=kept;
        // Pale: grey and weaker, never brighter than its opacity, unchanged at zero.
        const DWORD from[]={0xffff0000,0x80402010,0};DWORD to[3];motion::pale(to,from,3,0);assert(equal(from,from+3,to));
        motion::pale(to,from,3,1);for(DWORD p:to)assert((p&255)<=p>>24&&(p>>8&255)<=p>>24&&(p>>16&255)<=p>>24);
        assert((to[0]>>16&255)-(to[0]&255)<40&&to[0]>>24<0xb0);
        // The light lies on the rim next to the pointer and nowhere else.
        vector<uint32_t> px;GlassMath::glint(px,0,0,600,200,600,200,40,300,0,1,1);
        assert(px[300]>>24>150&&!px[100*600+300]&&!px[199*600+300]&&!px[0]&&!px[40]&&px[260]>>24<=px[300]>>24);
        // The slider of the volume in the capsule.
        Capsule cap;cap.room=500;cap.right=250;cap.player=cap.open=true;cap.loud=.5f;cap.snap();Canvas c(700,236);c.begin();cap.draw(c);c.end();
        assert(cap.hit(207,161)==Capsule::Loud&&abs(cap.loudAt(30+54+123)-.5f)<.01f&&cap.loudAt(0)==0&&cap.loudAt(700)==1&&cap.hit(65,161)==Capsule::Mute);
        assert(cap.hit(100,70)!=Capsule::ShowFull);cap.song.title=L"x";c.begin();cap.draw(c);c.end();assert(cap.hit(100,70)==Capsule::ShowFull);
        // The drop: it swings past its place once, and comes to rest.
        cap.unfold(false);cap.snap();cap.unfold(true);double t=1000;float top=0;int steps=0;cap.advance(t);
        while(cap.advance(t+=8)&&steps<400){top=max(top,cap.expand.value);steps++;}
        assert(top>1.02f&&top<1.12f&&steps<120&&cap.expand.value==1);
        // The player on the whole screen.
        FullPlayer face;cap.song={L"",L"x",L"y",true,true,true,true,true,60,240};Canvas s(1200,800);s.begin();face.draw(s,cap);s.end();
        assert(face.hit(600,650)==transport::Toggle&&face.hit(600,584)==FullPlayer::Line&&abs(face.along(FullPlayer::Line,600)-.5f)<.01f&&face.hit(1156,44)==FullPlayer::Close&&face.hit(600,724)==FullPlayer::Loud);
        cap.song.seek=false;s.begin();face.draw(s,cap);s.end();assert(face.hit(600,584)==-1);
        puts("PASS stack of widgets, pale widgets, light on the rim, volume in the capsule, drop and full-screen player");
    }
    meteo::city=L"Новый Уренгой";meteo::last=time(nullptr);meteo::current={meteo::city,-20,2,time(nullptr)};
    meteo::save();meteo::city.clear();meteo::current={};meteo::load();
    printf("Cyrillic weather cache roundtrip=%d\n",int(meteo::city==L"Новый Уренгой"&&meteo::current.degree==-20));
    meteo::last=time(nullptr);meteo::current.at-=7*3600;meteo::save();meteo::load();assert(meteo::current.code==-1); // hours old: not the weather now
    meteo::known=false;
    {
        string geo=R"({"results":[{"id":1,"name":"Берлин","latitude":52.5,"longitude":13.4,"country":"Германия","admin1":"Берлин"},)"
            R"({"id":2,"name":"Берлин","latitude":44.4,"longitude":-71.2,"country":"США"},{"id":3,"name":"Без координат"}]})";
        auto list=meteo::places(geo);
        assert(list.size()==2&&list[0].name==L"Берлин"&&list[0].region==L"Берлин, Германия"&&list[1].region==L"США"&&list[1].lon==-71.2);
        assert(meteo::places("{\"generationtime_ms\":0.4}").empty()&&meteo::places("").empty());
        string day=R"({"current_units":{"temperature_2m":"C"},"current":{"temperature_2m":-3.6,"weather_code":71,"is_day":0},)"
            R"("daily_units":{"weather_code":"wmo"},"daily":{"weather_code":[71,3,0],"temperature_2m_max":[1.2,2,9.7],"temperature_2m_min":[-5,-1.5,0]}})";
        meteo::Result r{L"x"};
        assert(meteo::parse(day,r)&&r.degree==-4&&r.code==71&&r.night&&r.days[2].high==10&&r.days[0].low==-5&&r.days[3].code==-1);
        meteo::Result bad{L"x"};assert(!meteo::parse("{\"error\":true}",bad)&&bad.code==-1);
        // A name the service does not know asks once and does not repeat the request at once.
        meteo::city=L"Берллин";meteo::current={};meteo::busy=true;meteo::pending={L"Берллин"};meteo::pending.missing=true;
        meteo::receive();assert(meteo::failed&&meteo::current.missing&&!meteo::busy&&time(nullptr)-meteo::last<5);
        meteo::found=list;meteo::similar=false;meteo::chooseFirst=true;
        assert(meteo::receiveSearch(meteo::searchTurn,true)&&!meteo::receiveSearch(meteo::searchTurn+1,true));
        meteo::forget();meteo::city.clear();meteo::current={};meteo::failed=false;
        puts("PASS weather: places, five days, unknown city");
    }
    prefs={};motion::options={};
    layout.fit(1920,1080,1080,1);dockLayer.set(dock,layout.x,layout.y,layout.w,layout.h);
    dockLayer.aim(true,0);
    paintDock();motion::options.speed=0;
    overlayProc(dock,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(100,121));
    overlayProc(dock,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(177,121));
    overlayProc(dock,WM_CAPTURECHANGED,0,0);
    int orderFirst=order[0];loadOrder();
    assert(!didDrag&&orderFirst!=0&&orderFirst==order[0]);
    printf("Cancelled drag: memory first=%d file first=%d, didDrag=%d\n",orderFirst,order[0],didDrag);
    motion::Layer moving;
    moving.wanted=true;moving.x=12;moving.y=65;
    moving.moveTo(1220,221,1000,0);
    auto midX=moving.x+lround(moving.travelX.value(1200));
    assert(midX>12&&midX<1220);
    moving.moveTo(12,65,1200,0);
    assert(moving.x+lround(moving.travelX.value(1200))==midX);
    moving.stopMove(1270);assert(moving.x<=midX&&!moving.travelX.active(1300));
    puts("PASS animated widget reversal and interruption");
    Countdown clockTest;
    clockTest.add(1,300);assert(clockTest.text()==L"01:00");
    clockTest.toggle(10400);clockTest.update(170400);assert(clockTest.text()==L"00:50");
    clockTest.add(1,170400);assert(clockTest.paused&&clockTest.text()==L"01:50");
    clockTest.toggle(180000);
    assert(!clockTest.update(289899)&&clockTest.update(289900)&&!clockTest.update(301000));
    assert(clockTest.finished&&clockTest.text()==L"00:00");
    clockTest.add(200,308000);assert(!clockTest.finished&&clockTest.text()==L"99:59");
    prefs={};activeName=L"A very very very long name";
    for(int width:{760,820,1000,1152,1280,1366,1536,1920,2560}){
        Canvas strip(width,46);
        for(int style:{0,1,2,3})for(bool local:{true,false}){
            prefs.bar=style;
            ownApp=local;notesApp=local&&style;strip.begin();topBar(strip,width);strip.end();
            for(auto& [zone,id]:barAreas)assert(barHit(zone.x+zone.w*.5f,zone.y+zone.h*.5f)==id);
            capsule.measure(width);
            if(!capsule.visible())continue;
            capsule.over=true;capsule.snap();
            for(auto& [rect,id]:barAreas)assert(rect.x+rect.w<=(width-capsule.span.value)*.5f||
                                                rect.x>=(width+capsule.span.value)*.5f);
            // The second circle must not reach the icons either.
            meteo::city=L"Город";meteo::current.code=3;
            if(capsule.circle())for(auto& [rect,id]:barAreas)assert(rect.x+rect.w<=width*.5f||rect.x>=(width+capsule.span.value)*.5f+33);
            meteo::city.clear();meteo::current={};
        }
    }
    puts("PASS timer pause/resume, completion, cap and menu clearance at nine widths");
    auto& ui=spaceUI;
    ui.page=Manager;ui.tabs.clear();ui.tabs.emplace_back(root);ui.folders=vector<wstring>(7,root);
    ui.tab=0;ui.scroll=ui.maxScroll=0;ui.filter.clear();ui.chosen=-1;ui.focus=-1;
    mt19937 random(71791);
    int ids[]={42,43,45,46,47,330,331,332,333,334,335,350,351,352,353,354,355,300,301,302,303,304,305,306};
    for(int trial=0;trial<8000;trial++){
        int id=ids[random()%size(ids)];ui.folderAction(id,false);
        assert(ui.tab>=0&&ui.tab<int(ui.tabs.size())&&ui.tabs.size()<=6);
    }
    puts("PASS 8000 tab and folder navigation operations");

    quick.search=true;quick.query=L"Файлы";quick.match();
    assert(quick.matches.size()==3&&quick.matches[0]==Files&&quick.found.back().kind==Found::Web); // also "одинаковые файлы"
    quick.query=L"_no_match_";quick.match();assert(quick.matches.size()==1&&quick.found[0].kind==Found::Web);
    prefs.widgets=true;paintWidgets();auto art=prefs.art;
    mouse={20,260};overlayProc(widgets[2],WM_LBUTTONDOWN,MK_LBUTTON,0);
    mouse={2300,1600};overlayProc(widgets[2],WM_MOUSEMOVE,MK_LBUTTON,0);
    overlayProc(widgets[2],WM_LBUTTONUP,0,0);
    assert(art==prefs.art&&prefs.widgetX[2]==10000&&prefs.widgetY[2]==10000);
    prefs.load();assert(prefs.widgetX[2]==10000&&prefs.widgetY[2]==10000);
    invoke(144);assert(prefs.widgetX[2]==-1&&prefs.widgetY[2]==-1);
    puts("PASS search and widget drag, bounds, save and reset");
    {
        // The draft of the widgets: moves, sticks, resets and is stored only when saved.
        prefs={};fillPlan();assert(!plan.changed&&plan.x[1]>plan.x[0]&&plan.y[2]>plan.y[0]);
        int home=plan.x[1];
        plan.move(1,900,500);assert(plan.x[1]==900&&plan.y[1]==500);
        plan.move(1,sw-plan.w(1)-3,500);assert(plan.x[1]==sw-18-180-12);
        plan.move(1,9999,-500);assert(plan.x[1]==sw-plan.w(1)&&plan.y[1]==plan.top);
        plan.move(1,plan.x[0]+198+5,plan.y[0]+4);assert(plan.x[1]==plan.x[0]+198&&plan.y[1]==plan.y[0]);
        fillPlan();assert(plan.x[1]==home&&prefs.widgetX[1]==-1);
        plan.move(1,900,500);plan.changed=true;savePlan();
        assert(!plan.changed&&prefs.widgetX[1]>0&&prefs.widgetX[0]==-1&&abs(widgetSpot(1).x-900)<=1);
        prefs={};prefs.load();fillPlan();assert(abs(plan.x[1]-900)<=1&&!plan.changed);
        fillPlan(true);assert(plan.changed&&plan.x[1]==home);savePlan();assert(prefs.widgetX[1]==-1);
        // The same by mouse on the small desktop of the settings page.
        auto& page=spaceUI;auto before=page.page;page.page=WidgetsPage;panelScale=1;
        Canvas shot(1060,640);shot.begin();page.paint(shot,1060,640);shot.end();
        auto spot=[&](float x,float y){return MAKELPARAM(int(page.desk.x+x*page.mapK),int(page.desk.y+y*page.mapK));};
        workspaceProc(settings,WM_LBUTTONDOWN,MK_LBUTTON,spot(100,150));assert(plan.held==0);
        workspaceProc(settings,WM_MOUSEMOVE,MK_LBUTTON,spot(1100,650));
        workspaceProc(settings,WM_LBUTTONUP,0,0);workspaceProc(settings,WM_CAPTURECHANGED,0,0);
        assert(plan.held==-1&&plan.changed&&plan.x[0]>900&&plan.y[0]>450&&prefs.widgetX[0]==-1);
        invoke(184);assert(!plan.changed&&plan.x[0]<20);page.page=before;
        puts("PASS widget plan: sticking, bounds, save, reset, cancel and dragging on the small desktop");
        prefs={};for(auto& on:prefs.widgetOn)on=true;
        fillPlan();
        for(int i=0;i<WidgetKinds;i++){
            assert(plan.x[i]>=0&&plan.x[i]+plan.w(i)<=sw&&plan.y[i]>=plan.top&&plan.y[i]+plan.h(i)<=plan.bottom);
            for(int j=0;j<i;j++)assert(plan.x[i]+plan.w(i)-24<=plan.x[j]||plan.x[j]+plan.w(j)-24<=plan.x[i]||
                plan.y[i]+plan.h(i)-24<=plan.y[j]||plan.y[j]+plan.h(j)-24<=plan.y[i]);
        }
        prefs.widgetSize[NoteW]=3;prefs.widgetSize[HoursW]=0;prefs.save();prefs={};prefs.load();
        assert(prefs.widgetSize[NoteW]==3&&prefs.widgetSize[HoursW]==0&&prefs.widgetSize[TodoW]==1&&prefs.widgetOn[MoneyW]);
        assert(widgetGrow(NoteW)>1&&widgetGrow(HoursW)<1);assert(widgetGrow(TodoW)==1);
        // A widget that grew over another one steps aside, a replaced one leaves its place and size.
        for(auto& on:prefs.widgetOn)on=false;
        prefs.widgetOn[MonthW]=prefs.widgetOn[ClockW]=true;fillPlan();
        plan.move(MonthW,400,300);plan.move(ClockW,620,300);savePlan();
        prefs.widgetSize[ClockW]=3;prefs.widgetX[ClockW]=MulDiv(450,10000,travelX(ClockW));settleWidget(ClockW);
        {
            float g=plan.k*widgetGrow(ClockW),m=plan.k*widgetGrow(MonthW),ax=plan.x[ClockW]+12*g,ay=plan.y[ClockW]+12*g,bx=plan.x[MonthW]+12*m,by=plan.y[MonthW]+12*m;
            assert(ax+180*g<=bx+1||bx+180*m<=ax+1||ay+180*g<=by+1||by+180*m<=ay+1);
            assert(plan.x[ClockW]+plan.w(ClockW)<=sw&&plan.y[ClockW]+plan.h(ClockW)<=usableBottom);
        }
        auto spotBefore=widgetSpot(MonthW);replaceWidget(MonthW,SunW);auto spotNow=widgetSpot(SunW);
        assert(!prefs.widgetOn[MonthW]&&prefs.widgetOn[SunW]&&abs(spotBefore.x-spotNow.x)<=1&&abs(spotBefore.y-spotNow.y)<=1);
        assert(roman(4)==L"IV"&&roman(24)==L"XXIV"&&roman(59)==L"LIX"&&roman(38)==L"XXXVIII");
        for(int face=0;face<int(size(clockFaces));face++)for(int hour:{0,12,23}){
            auto was=today;today.wHour=hour;today.wMinute=hour;prefs.clockFace=face;
            Canvas shot(204,204);shot.begin();{Transform tr(shot,at(12,12));widget(shot,ClockW);}assert(shot.end());today=was;
        }
        prefs.clockFace=4;prefs.loadRows=5;prefs.disks=6;prefs.money=9;prefs.moneyTo=5;prefs.greeted=true;prefs.note=titleKey(L"План");prefs.wallHidden=3;prefs.fileSize=96;
        prefs.save();prefs={};prefs.load();
        assert(prefs.clockFace==4&&prefs.loadRows==5&&prefs.disks==6&&prefs.money==9&&prefs.moneyTo==5&&prefs.greeted&&prefs.note==titleKey(L"План")&&prefs.wallHidden==3&&prefs.fileSize==96);
        {
            notes::Book book;notes::Entry a,b;a.title=L"План";a.changed=1;b.title=L"Новая";b.changed=2;book.items={a,b};
            assert(cardNote(book)==0);prefs.note=0;assert(cardNote(book)==1);
        }
        prefs={};prefs.save();fillPlan();
        puts("PASS clock faces, choices of the widgets, growing and replacing");
        // The dock by itself grows with the screen, a chosen size stays, and it always fits.
        {
            auto was=prefs;DockLayout big;
            big.fit(1920,1080,1080,1);assert(big.base56==56);big.fit(3840,2160,2160,1);assert(big.base56>85);
            big.fit(3840,2160,2160,2);assert(big.base56==56);
            for(int px:{32,56,104,128})for(int side:{0,1,2}){prefs.iconSize=px;prefs.side=side;big.fit(1366,768,768,1);assert(big.size<=px+.1f&&(side?big.base.h<=768:big.base.w<=1366));}
            prefs=was;puts("PASS dock icon sizes");
        }
        // The gallery: files come in as copies, bad ones are refused, the old picture moves in, films and GIF play.
        {
            auto was=prefs;const wchar_t* why=nullptr;const wstring pic=root+L"\\source.png",bad=root+L"\\bad.png";
            {Canvas c(320,200);c.begin();c.box({0,0,320,200},0,0x3366ff);c.end();c.save(pic.c_str());}
            if(auto f=_wfopen(bad.c_str(),L"wb")){fputs("no picture",f);fclose(f);}
            CopyFileW(pic.c_str(),(root+L"\\wallpaper.img").c_str(),FALSE);prefs.backdrop=3;Canvas::ownName.clear();prefs.save();prefs={};prefs.load();
            assert(prefs.backdrop==3&&Canvas::ownName==L"img-0.img"&&exists(Canvas::ownPath()));
            walls::refresh();assert(walls::list.size()==1);
            auto name=walls::add(pic,why);walls::refresh();assert(!name.empty()&&walls::list.size()==2&&walls::list[0].name==name&&!walls::list[0].moving&&exists(pic));
            assert(walls::add(bad,why).empty()&&why&&walls::add(root,why).empty());
            for(int kind:{0,1,2}){
                spaceUI.switchTo(Gallery);spaceUI.wallKind=kind;Canvas c(1060,640);c.begin();spaceUI.paint(c,1060,640);assert(c.end());
                int tiles=0;for(auto& [b,id]:spaceUI.targets)tiles+=id>=Space::WallTile;
                assert(tiles==(kind==0?5:kind==1?3:2));
            }
            spaceUI.wallKind=0;
            walls::remove(name);walls::remove(L"..\\source.png");walls::refresh();assert(walls::list.size()==1&&exists(pic));
            // The folder with sample films is given from outside, the suite itself carries none.
            if(auto media=_wgetenv(L"MACDESKTOP_MEDIA"))for(auto kind:{L"mp4",L"webm",L"gif"}){
                auto film=walls::add(wstring(media)+L"."+kind,why);
                if(film.empty()){printf("NOT PLAYED %ls\n",kind);continue;}
                assert(walls::moves(film));auto to=make_shared<wallpaper::State>();to->w=1920;to->h=1080;to->image=make_unique<Canvas>(1920,1080);to->window=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP,0,0,1920,1080,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
                auto px=static_cast<uint32_t*>(to->image->pixels);fill(px,px+1920*1080,0u);walls::player.paused=false;walls::player.start(film,to);
                auto spent=[]{FILETIME a,b,k,u;GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&u);return ((ULONGLONG(k.dwHighDateTime)<<32|k.dwLowDateTime)+(ULONGLONG(u.dwHighDateTime)<<32|u.dwLowDateTime))/10000;};const auto before=spent();
                Sleep(2600);printf("%d%% of one core, ",int((spent()-before)/26));const int seen=walls::player.frames;walls::player.paused=true;Sleep(150);const int held=walls::player.frames;Sleep(300);
                printf("%ls: by the card %d, failed %d, %d frames, after the pause %d\n",kind,int(walls::player.byCard),int(walls::player.failed),seen,int(walls::player.frames)-held);
                assert(!walls::player.failed&&seen>=20&&walls::player.frames==held);
                assert(px[0]>>24==255&&px[1920*1080-1]>>24==255&&count(px,px+1920*1080,px[0])<1920*540);
                to->image->save((wstring(media)+L"-"+kind+L".png").c_str());walls::player.halt();walls::remove(film);
                assert(!exists(walls::path(film))&&!exists(walls::path(film)+L".png"));
                printf("PASS %ls plays, repeats and pauses\n",kind);
            }
            Canvas::ownName.clear();walls::remove(L"img-0.img");walls::refresh();DeleteFileW((root+L"\\wallpaper.img").c_str());
            prefs=was;prefs.save();puts("PASS gallery of wallpapers");
        }
        prefs={};prefs.save();fillPlan();
        puts("PASS all widgets stand apart, inside the screen, and keep their sizes");

        int rise=0,set=0;auto close=[](int a,int b){return abs(a-b)<=4;};
        assert(sunTimes(52.52,13.4,2026,6,21,120,rise,set)&&close(rise,4*60+43)&&close(set,21*60+33));
        assert(sunTimes(52.52,13.4,2026,12,21,60,rise,set)&&close(rise,8*60+15)&&close(set,15*60+54));
        assert(!sunTimes(69.65,18.96,2026,12,21,60,rise,set));
        const Moment now{2026,12,28,15,30};Moment when;wstring text;
        auto reads=[&](const wchar_t* s,Moment m,const wchar_t* rest){return readWhen(s,now,when,text)&&when==m&&text==rest;};
        assert(reads(L"завтра 9:00 врач",{2026,12,29,9,0},L"Врач")&&reads(L"купить торт 31.12",{2026,12,31,-1,0},L"Купить торт"));
        assert(reads(L"25.05 День рождения",{2027,5,25,-1,0},L"День рождения")&&reads(L"14:00 звонок",{2026,12,29,14,0},L"Звонок"));
        assert(reads(L"через 40 минут чай",{2026,12,28,16,10},L"Чай")&&reads(L"через час",{2026,12,28,16,30},L""));
        assert(reads(L"в пятницу в 18:00 кино",{2027,1,1,18,0},L"Кино")&&reads(L"01.09.2027 отпуск",{2027,9,1,-1,0},L"Отпуск"));
        assert(!readWhen(L"просто текст 45.99",now,when,text)&&!readWhen(L"25:10",now,when,text));
        planner={};planner.todos={{L"Молоко\tи хлеб"},{L"Сделано",true}};planner.events={{{2027,1,2,8,5},L"Позже"},{{2026,12,30},L"Раньше",true}};
        planner.alarms={{6,45,31,false,L"Работа"}};planner.wait={0,2,29};planner.waitName=L"Високосный";assert(planner.save());
        planner={};planner.load();
        assert(planner.todos.size()==2&&planner.todos[0].text==L"Молоко и хлеб"&&planner.todos[1].done&&planner.left()==1);
        assert(planner.events.size()==2&&planner.events[0].text==L"Раньше"&&planner.events[0].told&&planner.events[1].when==Moment({2027,1,2,8,5}));
        assert(planner.alarms.size()==1&&planner.alarms[0].days==31&&!planner.alarms[0].on);
        assert(planner.nextWait(now)==Moment({2028,2,29})&&planner.nextWait({2028,2,29,9,0}).daysFrom({2028,2,29,9,0})==0);
        DeleteFileW(Planner::path().c_str());planner={};assert(planner.nextWait(now).daysFrom(now)==4);
        assert(plural(1,L"а",L"б",L"в")==wstring(L"а")&&plural(22,L"а",L"б",L"в")==wstring(L"б")&&plural(11,L"а",L"б",L"в")==wstring(L"в"));
        assert(rates::parse(R"({"result":"success","rates":{"USD":1,"EUR":0.8,"RUB":80.5}})")&&abs(rates::convert(4,"EUR","RUB")-402.5)<1e-9);
        assert(isnan(rates::convert(1,"EUR","XXX"))&&!rates::parse("{}")&&!rates::perDollar.empty());rates::perDollar.clear();
        meteo::Result hours;
        assert(meteo::parse(R"({"current":{"temperature_2m":1,"weather_code":3,"is_day":1},"hourly":{"time":["2026-12-28T22:00","2026-12-28T23:00","2026-12-29T00:00"],"temperature_2m":[1.4,-2.6,0],"weather_code":[3,71,0]}})",hours));
        assert(hours.hours[0].hour==22&&hours.hours[1].degree==-3&&hours.hours[1].code==71&&hours.hours[2].hour==0&&hours.hours[3].code<0);
        puts("PASS sun, dates in words, lists on disk, countdown, currency and hourly weather");
    }
    {
        auto is=[](const wchar_t* s,double v){auto r=calculate(s);return r&&abs(*r-v)<1e-9;};
        assert(is(L"2+2*2",6)&&is(L"(2+2)*2",8)&&is(L"-2^2",-4)&&is(L"2^3^2",512)&&is(L"200+10%",220)&&is(L"50%*80",40)&&is(L"1,5×4=",6));
        assert(is(L"5х3",15)&&is(L"корень 81",9)&&is(L"√(9+16)",5)&&is(L"sin 30",.5)&&is(L"10:4",2.5)&&is(L"2*пи",2*acos(-1)));
        for(auto s:{L"15",L"-5",L"1/0",L"2+",L"(1+2",L"привет",L"2+два",L"1,2,3+1",L"xx",L"Paint 3D",L""})assert(!calculate(s));
        assert(neat(1234567.891,10)==L"1\u00a0234\u00a0567,891"&&neat(-1234)==L"−1234"&&neat(.1+.2)==L"0,3"&&neat(0)==L"0"&&neat(12345)==L"12\u00a0345");
        auto to=[](const wchar_t* s){auto a=convertUnits(s);return a?a->copy:wstring(L"-");};
        assert(to(L"10 км в милях")==L"6,213712"&&to(L"5 фунтов")==L"2,267962"&&to(L"100 f в c")==L"37,77778"&&to(L"0 c в k")==L"273,15");
        assert(to(L"2 гб в мб")==L"2048"&&to(L"90 мин в ч")==L"1,5"&&to(L"36 км/ч в м/с")==L"10"&&to(L"12 in to cm")==L"30,48"&&to(L"3 м2 в см")==L"-");
        assert(to(L"5 км в кг")==L"-"&&to(L"10")==L"-"&&to(L"10 usd в eur")==L"-"&&to(L"5 яблок")==L"-");
        rates::perDollar={{"USD",1},{"EUR",.5},{"RUB",100}};
        assert(to(L"10 usd в eur")==L"-");prefs.on[MoneyNet]=true;
        assert(to(L"10 долларов в евро")==L"5"&&to(L"1000 руб в usd")==L"10"&&to(L"3 eur в rub")==L"600");
        // The greeting: every word stays above its caption and only grows, without jumps inside a stroke.
    for(int lang=0;lang<Greeting::words;lang++){
        float before=-1;
        for(auto& s:Greeting::word(lang).strokes){assert(s.at.size()==s.way.size()&&s.way[0]>=before);for(size_t i=1;i<s.way.size();i++)assert(s.way[i]>=s.way[i-1]&&s.way[i]-s.way[i-1]<12);before=s.way.back();}
        size_t last=0;for(float part:{0.f,.2f,.5f,1.f}){size_t n=0;for(auto& line:Greeting::written(lang,part))for(auto q:line){n++;assert(q.x>12&&q.x<Greeting::width-12&&q.y>12&&q.y<314);}assert(n>last);last=n;}
    }
    // The own language first, then all the others once.
    {set<int> seen;assert(Greeting::spoken(-600)==language()&&Greeting::spoken(0)==language());for(int i=0;i<Greeting::words;i++)seen.insert(Greeting::spoken(i*Greeting::turn+10));assert(seen.size()==size_t(Greeting::words));}
    // The currency widget: three at most, never the one they are counted in, never none.
    {const Pref was=prefs;prefs.money=0;prefs.moneyTo=3;assert(rates::target()=="RUB"&&(rates::chosen()==vector<int>{0,1,3}));
    rates::choose(7);assert((rates::chosen()==vector<int>{1,3,7}));rates::choose(3);rates::choose(7);rates::choose(1);assert(rates::chosen()==vector<int>{1});
    prefs.moneyTo=0;assert(rates::target()==rates::home());prefs=was;}
    prefs.on[MoneyNet]=false;rates::perDollar.clear();
        assert(webAddress(L"a я&")==L"https://www.google.com/search?q=%61%20%D1%8F%26");
        for(auto& u:units)assert(!*u.other||(unitOf(u.other)&&unitOf(u.other)->kind==u.kind));
        {
            // The same in the other languages.
            const Moment now{2026,12,28,15,30};Moment when;wstring text;
            auto reads=[&](int lang,const wchar_t* s,Moment m,const wchar_t* rest){language()=lang;return readWhen(s,now,when,text)&&when==m&&text==rest;};
            assert(reads(Uk,L"післязавтра о 9:00 лікар",{2026,12,30,9,0},L"Лікар")&&reads(Uk,L"через 2 години чай",{2026,12,28,17,30},L"Чай")&&reads(Uk,L"в п'ятницю кіно",{2027,1,1,-1,0},L"Кіно"));
            assert(reads(De,L"morgen um 9:00 Arzt",{2026,12,29,9,0},L"Arzt")&&reads(De,L"in einer Stunde Tee",{2026,12,28,16,30},L"Tee")&&reads(De,L"25.05. Geburtstag",{2027,5,25,-1,0},L"Geburtstag"));
            assert(reads(En,L"tomorrow at 9:30 pm Meeting",{2026,12,29,21,30},L"Meeting")&&reads(En,L"in 20 minutes tea",{2026,12,28,15,50},L"Tea")&&reads(En,L"5/25 Birthday",{2027,5,25,-1,0},L"Birthday"));
            assert(reads(En,L"9am call",{2026,12,29,9,0},L"Call")&&reads(En,L"9/1/2027 Vacation",{2027,9,1,-1,0},L"Vacation")&&reads(En,L"12:00 am x",{2026,12,29,0,0},L"X")&&!readWhen(L"meeting in room 5",now,when,text));
            assert(reads(Sk,L"zajtra o 9:00 stretnutie",{2026,12,29,9,0},L"Stretnutie")&&reads(Sk,L"o 20 minút čaj",{2026,12,28,15,50},L"Čaj")&&reads(Sk,L"v stredu kino",{2026,12,30,-1,0},L"Kino"));
            assert(reads(Zh,L"明天9:00开会",{2026,12,29,9,0},L"开会")&&reads(Zh,L"20分钟后喝茶",{2026,12,28,15,50},L"喝茶")&&reads(Zh,L"5月25日 生日",{2027,5,25,-1,0},L"生日")&&reads(Zh,L"2027/9/1 假期",{2027,9,1,-1,0},L"假期"));
            const wchar_t* days[][3]={{L"8:00 по будням",L"8:00 по выходным",L"8:00 каждый день"},{L"8:00 по буднях",L"8:00 по вихідних",L"8:00 щодня"},{L"8:00 werktags",L"8:00 am Wochenende",L"8:00 täglich"},
                {L"8:00 weekdays",L"8:00 weekends",L"8:00 every day"},{L"8:00 pracovné dni",L"8:00 víkendy",L"8:00 denne"},{L"8:00 工作日",L"8:00 周末",L"8:00 每天"}};
            for(int l=0;l<LangCount;l++){
                language()=l;int h=0,m=0;size_t last;assert(clockAt(split(days[l][0]),0,h,m,last)&&h==8);
                assert(alarmDays(days[l][0])==31&&alarmDays(days[l][1])==96&&alarmDays(days[l][2])==127&&alarmDays(L"8:00")==0);
                assert(!saysToday(L"15:30 x")&&saysToday(dateWords().day[1]));
                for(auto& w:words)for(auto one:w)assert(one&&*one);
            }
            language()=En;assert(neat(1234567.5)==L"1,234,567.5"&&is(L"1,234.5+0.5",1235)&&is(L"root 81",9)&&to(L"10 miles to km")==L"16.09344"&&to(L"12 inches in cm")==L"30.48");
            language()=De;assert(to(L"10 meilen in km")==L"16,09344"&&plural(2,L"a",L"b",L"c")==wstring(L"c"));
            language()=Sk;assert(to(L"5 libier na kg")==L"2,267962"&&plural(3,L"a",L"b",L"c")==wstring(L"b")&&plural(22,L"a",L"b",L"c")==wstring(L"c"));
            language()=Zh;assert(to(L"5公里 米")==L"5000");
            language()=Uk;assert(to(L"5 миль в км")==L"8,04672"&&follow(L"Notizen",L"Заметки")==L"Нотатки"&&follow(L"Моё",L"Заметки")==L"Моё");
            language()=Ru;
        }
        puts("PASS sums, percent, units, currency and wrong input in the search");

        launcher.apps={{L"Альфа",L"a"},{L"Бета",L"b"},{L"Вега",L"v"}};usage={};
        for(int i=0;i<3;i++)usage.add(L"b");usage.add(L"a");usage.add(L"a");usage.add(L"v");
        usage={};usage.load();assert(usage.top(3)==vector<wstring>({L"b",L"a"}));
        launcher.put(L"a",0,L"Папка");launcher.put(L"v",0);launcher.groups.clear();launcher.loadGroups();launcher.reset();
        assert(launcher.groups.size()==1&&launcher.groups[0].ids.size()==2&&launcher.view==vector<int>({Launcher::Folders,1})&&launcher.often==vector<int>({1,0}));
        launcher.inside=0;launcher.match();assert(launcher.view==vector<int>({0,2}));
        launcher.query=L"а";launcher.match();assert(launcher.view.size()==3&&launcher.inside==-1&&launcher.often.empty());
        launcher.reset();launcher.put(L"a",-1);launcher.put(L"v",-1);assert(launcher.groups.empty()&&launcher.view.size()==3);
        quick.query=L"вега";quick.match();assert(quick.found[0].kind==Found::Program&&quick.matches[0]==Quick::Other);
        quick.query=L"6*7";quick.match();assert(quick.matches[0]==Quick::Other&&quick.found[0].value==L"42");
        quick.query.clear();quick.match();assert(quick.found.size()==2&&quick.matches[0]==Quick::Other&&quick.matches.size()>9);
        {
            // Only programs are left, and the search puts the closest and the used ones first.
            const wstring sys=L"{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}\\",wow=L"{D65231B0-B2F1-4857-A4CE-A8E7C6EA7D27}\\";
            vector<Launcher::App> all={{L"Power Automate",L"a!b"},{L"Developer PowerShell",L"d"},{L"Windows PowerShell",sys+L"powershell.exe"},{L"Windows PowerShell (x86)",wow+L"powershell.exe"},
                {L"Только 32",wow+L"only.exe"},{L"Node.js website",L"https://nodejs.org/"},{L"Справка",L"C:\\a\\help.CHM"},{L"Лицензия",L"C:\\a\\l.rtf"},{L"Службы",sys+L"services.msc"},
                {L"Игра",L"steam://rungameid/1"},{L"Чтец",L"Company.Pdf"},{L"Uninstall Node.js",L"u"},{L"Empowered",L"e"}};
            Launcher::tidy(all);assert(all.size()==8&&none_of(all.begin(),all.end(),[](auto& a){return a.name==L"Windows PowerShell (x86)"||a.name==L"Справка";}));
            launcher.apps=all;usage={};auto names=[&](const wchar_t* text){wstring out;for(int i:launcher.found(text))out+=launcher.apps[i].name+L";";return out;};
            assert(names(L"power")==L"Power Automate;Windows PowerShell;Developer PowerShell;Empowered;");
            assert(names(L"win pow")==L"Windows PowerShell;"&&names(L"нет такого").empty());
            usage.count[sys+L"powershell.exe"]=3;assert(names(L"power").starts_with(L"Windows PowerShell;Power Automate;"));
            auto& cut=Launcher::lines(L"Интегрированная среда сценариев");assert(!cut.second.empty()&&cut.first+L" "+cut.second==L"Интегрированная среда сценариев");
            assert(Launcher::lines(L"Paint").second.empty());
        }
        launcher.apps.clear();usage={};launcher.reset();quick={};DeleteFileW(Usage::path().c_str());DeleteFileW(Launcher::groupPath().c_str());
        puts("PASS often used programs, folders of programs and mixed search results");
    }
    {
        assert(newName(L"IMG_1.JPG",L"Отпуск ##",7)==L"Отпуск 07.JPG"&&newName(L"a.txt",L"*-#",12)==L"a-12.txt"&&newName(L"a.txt",L"Имя",3)==L"Имя 3.txt");
        assert(newName(L"IMG_IMG.png",L"img > Фото",1)==L"Фото_Фото.png"&&newName(L"Папка.old",L"#",1,true)==L"1"&&newName(L".git",L"x#",1)==L"x1");
        wstring dir=root+L"\\files";CreateDirectoryW(dir.c_str(),nullptr);CreateDirectoryW((dir+L"\\sub").c_str(),nullptr);
        auto put=[&](const wchar_t* name,const string& text){auto f=_wfopen((dir+L"\\"+name).c_str(),L"wb");fwrite(text.data(),1,text.size(),f);fclose(f);};
        put(L"1.txt","one");put(L"2.txt","two");put(L"3.txt","six");put(L"sub\\1.txt","one");
        string big(200000,'x');put(L"big1",big);put(L"sub\\big2",big);big.back()='y';put(L"big3",big);
        auto path=[&](const wchar_t* s){return dir+L"\\"+s;};
        vector<wstring> a{path(L"1.txt"),path(L"2.txt")},b{path(L"2.txt"),path(L"1.txt")};
        assert(Renaming::problem(a,b).empty()&&Renaming::apply(a,b));wstring text;
        assert(readText(path(L"1.txt"),text)&&text==L"two"&&Renaming::apply(a,b)&&readText(path(L"1.txt"),text)&&text==L"one");
        assert(!Renaming::problem(a,{path(L"x"),path(L"x")}).empty()&&!Renaming::problem(a,{path(L"3.txt"),path(L"9")}).empty()&&!Renaming::problem(a,{path(L"a?"),path(L"9")}).empty()&&!Renaming::problem(a,a).empty());
        // A failure in the middle leaves every name as it was.
        assert(!Renaming::apply({path(L"1.txt"),path(L"absent")},{path(L"n1"),path(L"n2")})&&exists(path(L"1.txt"))&&!exists(path(L"n1")));
        assert(!Renaming::apply(a,{path(L"n1"),path(L"no\\n2")})&&exists(path(L"1.txt"))&&exists(path(L"2.txt"))&&!exists(path(L"n1")));
        Digger d;d.start(true,dir,nullptr,0);
        assert(!d.busy&&d.rows.size()==4&&d.rows[0].bytes==200000&&d.rows[0].group==d.rows[1].group&&d.rows[2].group==d.rows[3].group&&d.rows[1].group!=d.rows[2].group);
        d.start(false,dir,nullptr,0);
        assert(d.rows.size()==6&&d.rows[0].path==path(L"sub")&&d.rows[0].directory&&d.rows[0].bytes==200003);
        auto& u=spaceUI;auto page=u.page;u.page=Manager;u.navigate(dir);assert(u.entries.size()==6);
        u.openTool(Space::Twins,dir);assert(u.digger.rows.size()==4);
        invoke(903);assert(u.doomed==set<int>({1,3}));
        invoke(1000);assert(!u.doomed.count(0));invoke(1001);invoke(1000);assert(u.doomed.count(0)&&!u.doomed.count(1));
        Canvas shot(1060,640);shot.begin();u.paint(shot,1060,640);shot.end();
        invoke(900);assert(!u.tool&&u.entries.size()==6);
        u.renaming.list=a;u.openTool(Space::Rename,dir);for(wchar_t ch:wstring(L"Новый #"))workspaceProc(settings,WM_CHAR,ch,0);
        shot.begin();u.paint(shot,1060,640);shot.end();
        assert(u.renaming.pattern==L"Новый #");invoke(901);assert(exists(path(L"Новый 1.txt"))&&exists(path(L"Новый 2.txt"))&&!u.renaming.made.empty());
        invoke(902);assert(exists(path(L"1.txt"))&&u.renaming.made.empty());invoke(900);
        tags.set(path(L"2.txt"),3);assert(tags.save());tags.all.clear();tags.load();assert(tags.of(path(L"2.TXT"))==3);
        invoke(913);u.index();assert(u.view.size()==1&&u.entries[u.view[0]].name==L"2.txt");invoke(913);u.index();assert(u.view.size()==6);
        for(int flag:{FileInfo,FileColumns}){prefs.on[flag]=true;u.refresh();u.chosen=0;shot.begin();u.paint(shot,1060,640);shot.end();prefs.on[flag]=false;}
        assert(!u.aboveItems.empty()&&u.belowPath==path(L"sub")&&u.belowItems.size()==2);
        u.refresh();tags.all.clear();
        string cut(23999,'a');cut+="\xd1\x8f\xd1\x8f";put(L"long.txt",cut);assert(readText(path(L"long.txt"),text)&&text==wstring(23999,L'a'));
        put(L"bin",string("a\0b",3));assert(!readText(path(L"bin"),text));put(L"cp",string("\xcf\xf0"));assert(readText(path(L"cp"),text)&&!text.empty());
        glance.look(path(L"1.txt"));assert(glance.readable&&glance.text==L"one"&&!glance.folder);shot.begin();glance.draw(shot,940,640);shot.end();
        glance.look(path(L"sub"));assert(glance.folder&&glance.inside==2);
        fileIndex.start({dir,dir+L"\\sub"},nullptr,0);
        assert(fileIndex.find_(L"1.TXT",9).size()==2&&fileIndex.find_(L"big",9).size()==3&&fileIndex.find_(L"big",2).size()==2);
        fileIndex.stop();assert(fileIndex.find_(L"big",9).empty());
        assert(archiveOf(dir+L"\\a.zip").empty());put(L"a.zip","x");assert(archiveOf(dir+L"\\a.zip\\b\\c.txt")==dir+L"\\a.zip"&&archiveOf(dir).empty());
        u.navigate(root);u.page=page;filesystem::remove_all(dir);
        puts("PASS new names and the way back, equal files, sizes, marks, columns, look at a file and name index");
    }
    {
        // Every key of the calculator, by the characters that press it.
        auto after=[](const wchar_t* keys){
            calc::Engine e;for(auto p=keys;*p;p++)e.press(*p==L'n'?calc::Negate:*p==L'c'?calc::Clear:calc::Window::typedKey(*p));return e;
        };
        auto shows=[&](const wchar_t* keys,const wchar_t* want){
            auto got=after(keys).shown();
            if(got!=want)printf("calculator %ls gave %ls, expected %ls\n",keys,got.c_str(),want);
            assert(got==want);
        };
        for(int m=0;m<1440;m++){
            auto t=Tone::at(m),next=Tone::at((m+1)%1440); // no jumps, midnight included
            assert(abs(t.red-next.red)<.02f&&abs(t.gamma-next.gamma)<.02f&&t.gamma>.5f);
        }
        auto light=[](int hour){BYTE px[4]{120,120,120,255};Tone::at(hour*60).apply(px,1);assert(px[3]==255);return px[0]+px[1]+px[2];};
        assert(light(12)>light(19)&&light(19)==360&&light(19)>light(2)&&light(2)>90);
        shows(L"",L"0");shows(L"2+3*4=",L"14");shows(L"20-6/3*2=",L"16");shows(L"0,1+0,2=",L"0.3");shows(L"0,1+0,2-0,3=",L"0");
        shows(L"5+3===",L"14");shows(L"5+=",L"10");shows(L"5+*3=",L"15");shows(L"5+3=2",L"2");shows(L"5+3=*2=",L"16");
        shows(L"200+10%=",L"220");shows(L"200*10%=",L"20");shows(L"50%",L"0.5");
        shows(L"7n",L"-7");shows(L"8-n5=",L"13");shows(L"n5+6=",L"1");shows(L"5+3=n",L"-8");
        shows(L"123\b\b",L"1");shows(L"1\b\b",L"0");shows(L"1,,5",L"1.5");shows(L",5",L"0.5");shows(L"007",L"7");
        shows(L"12+3c4=",L"16");shows(L"12+3cc",L"0");shows(L"1/0=",L"Ошибка");shows(L"1/0=+",L"Ошибка");shows(L"1/0=5",L"5");shows(L"1/0=c",L"0");
        shows(L"1234567,25",L"1,234,567.25");shows(L"12345678901234567",L"123,456,789,012,345");shows(L"123n",L"-123");shows(L"1234n",L"-1,234");
        shows(L"999999999999999*999999999999999=",L"9.99999999999998e+29");shows(L"1/3*3=",L"1");
        assert(after(L"12+3*").line()==L"12+3×"&&after(L"12+3=").line()==L"12+3"&&after(L"12+3").clearsEntry()&&!after(L"12+3=").clearsEntry());
        calc::Engine e;
        assert(e.paste(L" 1 234,5 ")&&e.now==1234.5&&!e.paste(L"12abc")&&!e.paste(L"")&&!e.paste(L"1.2.3")&&!e.paste(L"inf")&&e.now==1234.5);
        assert(e.paste(L"1,234,567.5")&&e.now==1234567.5&&e.paste(L"1,234,567")&&e.now==1234567&&e.paste(L"0,5")&&e.now==.5);
        for(auto& row:calc::Window::keys)for(int id:row){
            int r=int(&row-calc::Window::keys),col=int(find(row,row+4,id)-row);auto b=calc::Window::button(r,col);
            assert(calc::Window::hit(b.x+31,b.y+31)==id&&b.x+b.w<calc::Window::width&&b.y+b.h<calc::Window::height);
        }
        puts("PASS calculator: precedence, percent, repeats, corrections, errors, long numbers and pasting");
    }
    {
        // The dock: own programs, dividers and sets survive a restart, broken lines do not hurt.
        defaultOrder();
        assert(addPin({L"C:\\a\\Игра.exe",L"C:\\a\\Игра.exe",L"Игра"},2)&&!addPin({L"c:\\A\\игра.exe",L"",L"Ещё раз"},0));
        assert(addPin({L"shell:AppsFolder\\X_1!App",L"",L"Магазин\tи"},100));
        order.insert(order.begin()+1,Divider);
        assert(order[3]==Count&&order[leftEnd()-1]==Count+1&&order[leftEnd()]==Bin&&itemName(Count)==L"Игра"&&itemName(Divider).empty());
        auto want=order;saveOrder(1);defaultOrder();assert(!loadOrder(2)&&loadOrder(1));
        assert(order==want&&pins.size()==2&&pins[0].exe==L"C:\\a\\Игра.exe"&&pins[1].name==L"Магазин и"&&pins[1].exe.empty());
        removeItem(3);assert(pins.size()==1&&order[leftEnd()-1]==Count&&itemName(Count)==L"Магазин и");
        int places=int(order.size());removeItem(leftEnd());assert(int(order.size())==places&&order.back()==Bin); // the bin stays
        // A guest is an open program: it is not saved, and pinning it makes it a usual one.
        assert(addPin({L"C:\\b\\Гость.exe",L"C:\\b\\Гость.exe",L"Гость"},leftEnd()));guests.insert(Count+1);
        assert(pinEnd()==leftEnd()-1);saveOrder(2);
        assert(addPin({L"c:\\b\\гость.EXE",L"C:\\b\\гость.exe",L"Гость"},0)&&guests.empty()&&order[0]==Count+1&&pins.size()==2);
        assert(loadOrder(2)&&pins.size()==1&&guests.empty());
        assert(readDock({L"i 3",L"i 3",L"i 999",L"i -4",L"p bad",L"s",L"чушь",L"p a\tb\tc"})&&order.size()==4&&order[2]==Count);
        assert(!readDock({})&&!readDock({L"p x"}));
        layout.fit(1920,1080,1080,1);Canvas c(layout.w,layout.h);c.begin();layout.draw(c);c.end();
        assert(layout.hit(layout.hits[1].x+2,layout.hits[1].y+9)==1&&layout.hit(layout.hits[3].x+9,layout.hits[3].y+9)==3);
        defaultOrder();
        assert(unread(L"(3) Discord",L"Discord")==3&&unread(L"Telegram (12)",L"Telegram")==12&&unread(L"(99+) Чат",L"")==99);
        assert(!unread(L"Фото (2).jpg",L"Просмотр")&&!unread(L"(без имени)",L"")&&!unread(L"()",L"")&&!unread(L"(5",L""));
        puts("PASS dock: own programs, dividers, sets and unread messages");
    }
    {
        // Glass: the rim bends the picture behind it, the middle of a hollow plate stays transparent.
        vector<uint32_t> px(400*200);for(int y=0;y<200;y++)for(int x=0;x<400;x++)px[y*400+x]=x/20%2?0xffffff:0x203040;
        auto shot=Shot::from(px.data(),400,200,{0,0,400,200});vector<uint32_t> out;
        assert(shot&&!Shot::from(px.data(),400,200,{500,0,600,50}));
        GlassMath::plate(out,shot.get(),50,50,240,80,30,darkDock,1);
        assert(out.size()==240*80&&!(out[0]>>24)&&(out[40*240+120]>>24)<90&&(out[40*240+1]>>24)>200);
        for(auto p:out)for(int c=0;c<24;c+=8)assert((p>>c&255)<=(p>>24)); // premultiplied
        GlassMath::plate(out,shot.get(),50,50,240,80,30,darkPanel,1);assert(out[40*240+120]>>24==255);
        // The letters must stay readable on any background.
        for(uint32_t back:{0x000000u,0xffffffu,0x808080u,0xffe040u}){
            fill(px.begin(),px.end(),back);auto one=Shot::from(px.data(),400,200,{0,0,400,200});
            auto light=[&](const Look& l){GlassMath::plate(out,one.get(),50,50,240,80,30,l,1);auto p=out[52*240+120];return (29*(p&255)+150*(p>>8&255)+77*(p>>16&255))/65280.f;};
            assert(light(lightPanel)>.66f&&light(darkPanel)<.34f&&light(clearGlass)<.56f&&light(barGlass)<.52f);
        }
        // Even at the edge of the screen and without a picture nothing is read outside of it.
        for(int x:{-30,0,380})GlassMath::plate(out,shot.get(),x,-20,90,60,30,clearGlass,1.5f);
        GlassMath::plate(out,nullptr,0,0,60,60,30,clearGlass,1);assert(out[30*60+30]>>24>100);
// The clear bar draws nothing under itself, over windows too. Its letters are dark on a bright place and white on a dark one.
        for(uint32_t back:{0xf4f4f4u,0x202020u}){
            vector<uint32_t> under(1920*40,back);prefs={};prefs.bar=2;prefs.dark=true;
            Canvas c(1920,32);c.behind=Shot::from(under.data(),1920,40,{0,0,1920,40});c.begin();topBar(c,1920);assert(c.end());GdiFlush();
            auto px=(const uint32_t*)c.pixels;int dark=0,bright=0;for(int i=0;i<1920*32;i++){auto v=px[i];if(v>>24>200)((v&255)>200?bright:dark)++;}
            printf("clear bar over %06x: middle %u, dark %d, bright %d\n",back,px[16*1920+960]>>24,dark,bright);
            assert((px[16*1920+960]>>24)<4&&(back>0x808080?dark>300&&bright<60:bright>300));prefs={}; // the knob in the switch sign stays white
        }
        // The live background takes every flake off the picture without a trace, also when snow turns into rain.
        auto wall=make_shared<wallpaper::State>();wall->w=300;wall->h=200;wall->window=GetDesktopWindow();wall->image=make_unique<Canvas>(300,200);
        auto dots=(uint32_t*)wall->image->pixels;for(int i=0;i<300*200;i++)dots[i]=0xff000000|unsigned(i)*2654435761u>>9;
        vector<uint32_t> clean(dots,dots+300*200);wallpaper::state=wall;
        for(int mood:{0,1,2,1}){for(int i=0;i<150;i++)assert(wallpaper::drift(mood));assert(!equal(clean.begin(),clean.end(),dots));}
        wallpaper::lift(dots,300);assert(equal(clean.begin(),clean.end(),dots));
        wallpaper::state.reset();wallpaper::flakes.clear();wallpaper::kind=-1;puts("PASS live background restores the picture");
        puts("PASS glass: bent rim, clear middle, readable letters, edges of the screen");
    }
    {
        // Reminders and alarms.
        planner={};planner.events={{{2026,5,4,15,30},L"Врач"},{{2026,5,4},L"Праздник"},{{2026,5,1,10,0},L"Давно"},{{2026,5,5,8,0},L"Завтра"}};
        planner.alarms={{7,30,31,true,L""},{7,30,96,true,L""},{7,30,0,true,L""},{7,30,127,false,L""}};
        auto calls=due({2026,5,4,7,30}); // a Monday
        assert(calls.size()==2&&calls[0].alarm&&!planner.alarms[2].on&&planner.alarms[0].on&&planner.events[2].told); // too old to be told
        calls=due({2026,5,4,9,0});assert(calls.size()==1&&calls[0].text==L"Праздник");
        assert(due({2026,5,4,15,29}).empty());calls=due({2026,5,4,15,30});assert(calls.size()==1&&calls[0].text==L"Врач"&&calls[0].title==L"Напоминание");
        assert(due({2026,5,4,15,31}).empty());calls=due({2026,5,5,8,20});assert(calls.size()==1&&calls[0].title==L"Пропущено в 08:00");
        assert(due({2026,5,9,7,30}).size()==1&&due({2026,5,10,7,31}).empty());
        auto keep=today;today={2026,5,1,4,12,0,0,0};quick={};quick.page=Quick::Month;
        assert(Quick::eventsOf(quick.shown()).size()==2);quick.day=5;assert(Quick::eventsOf(quick.shown()).size()==1);
        quick.shift=8;quick.day=0;assert((quick.shown()==Moment{2027,1,1}));
        float high=quick.h();quick.shift=0;assert(quick.h()==high+72);
        Canvas c(392,900);c.begin();quick.draw(c,0);c.end();
        bool add=false,event=false;for(auto& [b,id]:quick.buttons){add|=id==Quick::AddEvent;event|=id==Quick::Event+1;assert(b.y+b.h<=quick.h()-10);}
        assert(add&&event);today=keep;planner={};quick={};
        puts("PASS events in the month, reminders, missed ones and alarms by weekday");
    }
    {
        calc::Engine e;auto on=[&](double v,int key){e={};e.take(v);e.function(key);return e.now;};
        assert(on(30,calc::Sin)==.5&&on(60,calc::Cos)==.5&&on(45,calc::Tan)==1&&on(180,calc::Sin)==0);
        assert(on(5,calc::Factorial)==120&&on(81,calc::Root)==9&&on(27,calc::Root3)==3&&on(1000,calc::Lg)==3&&on(4,calc::Invert)==.25);
        on(-1,calc::Root);assert(e.error);on(90,calc::Tan);assert(e.error);on(2.5,calc::Factorial);assert(e.error);on(0,calc::Invert);assert(e.error);on(200,calc::Factorial);assert(e.error);
        e={};for(int k:{2,int(calc::Power),3,int(calc::Power),2,int(calc::Equal)})e.press(k);assert(e.now==512);
        e={};for(int k:{2,int(calc::Add),3,int(calc::Power),2,int(calc::Multiply),2,int(calc::Equal)})e.press(k);assert(e.now==20);
        e={};e.degrees=false;e.function(calc::Pi);e.function(calc::Cos);assert(e.now==-1);
        calc::Window w;calc::Window::wide=true;
        for(int r=0;r<5;r++)for(int j=0;j<4;j++){auto b=calc::Window::button(r,j+4);assert(w.over(b.x+31,b.y+31)==calc::Window::extra[r][j]&&b.x+b.w<calc::Window::full());}
        calc::Window::wide=false;assert(w.over(400,300)==-1);
        puts("PASS engineering calculator: functions, powers, errors and keys");
    }
    {
        // The piece of the screen: chosen with the pointer, an arrow, a hidden place, copied as whole pixels.
        vector<uint32_t> px(600*400);for(int i=0;i<600*400;i++)px[i]=i%600%2?0xffffff:0;
        Shooter s;s.shot=Shot::from(px.data(),600,400,{0,0,600,400});s.layer.image=make_unique<Canvas>(600,400);
        auto drag=[&](float x,float y,float a,float b){s.event(WM_LBUTTONDOWN,0,x,y);s.event(WM_MOUSEMOVE,0,a,b);s.event(WM_LBUTTONUP,0,a,b);};
        auto press=[&](int id){auto b=s.bar();s.event(WM_LBUTTONDOWN,0,b.x+28+id*46,b.y+26);s.event(WM_LBUTTONUP,0,b.x+28+id*46,b.y+26);};
        drag(400.4f,220.6f,100.7f,60.2f);assert(s.area.x==100&&s.area.y==60&&s.area.w==300&&s.area.h==160);
        press(Shooter::Hide);assert(s.tool==Shooter::Hide);drag(120,80,200,140);press(Shooter::Arrow);drag(220,90,330,180);assert(s.marks.size()==2);
        auto image=s.compose();assert(image&&image->width==300&&image->height==160);
        auto at=[&](int x,int y){return static_cast<uint32_t*>(image->pixels)[y*300+x];};
        assert(at(5,5)>>24==255&&(at(5,150)&0xffffff)!=(at(6,150)&0xffffff)&&at(40,40)==at(41,40)); // stripes stay outside, vanish inside
        assert((at(175,75)>>16&255)>200&&(at(175,75)>>8&255)<120); // red
        press(Shooter::Undo);assert(s.marks.size()==1);press(Shooter::Copy);assert(s.result==Shooter::Copy&&s.done);
        Shooter p;p.shot=s.shot;p.picking=true;p.layer.image=make_unique<Canvas>(600,400);p.event(WM_MOUSEMOVE,0,3,3);p.event(WM_LBUTTONDOWN,0,3,3);
        assert(p.result==Shooter::Copy&&Shooter::name(p.colourAt(p.pos.x,p.pos.y))==L"#FFFFFF");
        puts("PASS screenshot: area, arrow, hidden place, undo, pixels and pipette");
    }
    {
        // Sounds and recordings start with a correct head, own colours are readable, settings travel and come back.
        for(int k=0;k<chime::Kinds;k++){auto w=chime::make(chime::Kind(k));DWORD size;memcpy(&size,&w[40],4);assert(size+44==w.size()&&!memcmp(&w[8],"WAVE",4)&&w.size()<120000);
            int top=0;for(size_t i=44;i+1<w.size();i+=2)top=max(top,abs(int(short(w[i]|w[i+1]<<8))));assert(top>1500&&top<30000);}
        auto head=recorder::waveHead(1000,44100);assert(head.size()==44);
        vector<uint32_t> px(160*90,0x2060c0);auto tone=liveliest(px.data(),160,90);assert((tone&255)>(tone>>16&255));
        fill(px.begin(),px.end(),0x808080);assert(!liveliest(px.data(),160,90));fill(px.begin(),px.end(),0xffff20);tone=liveliest(px.data(),160,90);
        assert(.30*(tone>>16&255)+.59*(tone>>8&255)+.11*(tone&255)<130);
        auto before=prefs;prefs={};prefs.accent=4;prefs.save();defaultOrder();saveOrder();auto file=root+L"\\пример.zip";
        assert(packSettings(file));prefs.accent=2;prefs.save();removeItem(3);saveOrder();
        assert(unpackSettings(file));prefs={};prefs.load();assert(prefs.accent==4&&loadOrder()&&order[3]==Editor);
        assert(exists(root+L"\\previous\\settings.ini"));auto bad=root+L"\\bad.zip";{auto f=_wfopen(bad.c_str(),L"wb");fputs("not a zip",f);fclose(f);}
        assert(!unpackSettings(bad));prefs={};prefs.load();assert(prefs.accent==4);
        int rise=0,set=0;meteo::known=true;meteo::cityLat=52.52;meteo::cityLon=13.4;
        if(sunToday(rise,set)){assert(sunLight(rise)==405&&sunLight(set)==1170&&sunLight(0)==0&&sunLight(1439)<1440);for(int m=1;m<1440;m++)assert(sunLight(m)>=sunLight(m-1));}
        meteo::known=false;prefs=before;prefs.save();defaultOrder();
        puts("PASS sounds, colours, settings in a file and light by the sun");
    }
    {
        // A shortcut keeps its own copy only when it has arguments.
        auto link=[&](const wchar_t* name,const wchar_t* args){
            IShellLinkW* l=nullptr;IPersistFile* f=nullptr;wstring path=root+L"\\"+name;wchar_t exe[MAX_PATH]{};
            GetSystemDirectoryW(exe,MAX_PATH);wcscat(exe,L"\\cmd.exe");
            assert(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&l)))&&SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&f))));
            l->SetPath(exe);l->SetArguments(args);assert(SUCCEEDED(f->Save(path.c_str(),TRUE)));drop(f);drop(l);return path;
        };
        Pin plain=pinFor(link(L"Простой.lnk",L"")),kept=pinFor(link(L"С ключом.lnk",L"/k ver"));
        assert(sameName(fileName(plain.target),L"cmd.exe")&&plain.name==L"Простой"&&sameName(plain.exe,plain.target));
        assert(kept.target==root+L"\\Dock\\С ключом.lnk"&&exists(kept.target)&&sameName(fileName(kept.exe),L"cmd.exe"));
        // A document dropped on the editor opens there, next to the icons nothing starts.
        auto send=[&](float x,float y){
            const wchar_t files[]=L"C:\\Мои файлы\\Письмо.txt\0";
            HGLOBAL h=GlobalAlloc(GHND,sizeof(DROPFILES)+sizeof(files));auto d=(DROPFILES*)GlobalLock(h);
            d->pFiles=sizeof(DROPFILES);d->pt={lround(x),lround(y)};d->fWide=TRUE;memcpy(d+1,files,sizeof(files));GlobalUnlock(h);
            launchedItems=0;dropFiles((HDROP)h);return launchedItems;
        };
        defaultOrder();layout.fit(1920,1080,1080,1);Canvas c(layout.w,layout.h);c.begin();layout.draw(c);c.end();
        auto icon=layout.hits[Editor];
        assert(send(icon.x+icon.w/2,icon.y+icon.h/2)==1&&send(-50,-50)==0);
        puts("PASS dropped files and shortcuts");
    }
    {
        // The calendar and the clocks of other cities.
        assert(weekday(2026,12,28)==0&&weekday(2024,2,29)==3&&weekday(2000,1,1)==5&&weekday(2027,1,1)==4);
        for(int m=1,sum=0;m<=12;m++){sum+=monthDays(2025,m);assert(m<12||sum==365);}
        assert(monthDays(2024,2)==29&&monthDays(1900,2)==28&&monthDays(2000,2)==29);
        SYSTEMTIME winter{2026,1,0,15,22,30,0,0},summer{2026,7,0,15,22,30,0,0};
        auto city=[](const wchar_t* name)->const zones::City&{for(auto& z:zones::cities)if(!wcscmp(z.name,name))return z;abort();};
        assert(zones::clock(city(L"Токио"),winter)==L"07:30"&&zones::clock(city(L"Москва"),summer)==L"01:30");
        assert(zones::clock(city(L"Берлин"),winter)==L"23:30"&&zones::clock(city(L"Берлин"),summer)==L"00:30");
        assert(zones::clock(city(L"Нью-Йорк"),winter)==L"17:30"&&zones::clock(city(L"Дели"),winter)==L"04:00");
        for(auto& z:zones::cities)assert(z.name==wstring(L"Лондон")||zones::clock(z,winter)!=L"22:30"); // every key exists in Windows
        // The bar gives up its extras before it touches the capsule.
        prefs={};prefs.on[BarZone]=true;prefs.zone[0]=22;barLanguage=L"RU";bluetoothHere=true;
        for(int width:{760,1000,1280,1920,2560})for(int style=0;style<4;style++){
            prefs.bar=style;Canvas strip(width,46);strip.begin();topBar(strip,width);strip.end();capsule.measure(width);
            // The test computer has a battery. The short floating bar has no place left for the second city.
            bool city=any_of(barAreas.begin(),barAreas.end(),[](auto& a){return a.second==17;});
            assert(width<1900||(capsule.room>=180&&(city||!barFlat())));
        }
        barLanguage.clear();bluetoothHere=false;prefs={};
        puts("PASS calendar, other cities and room in the bar");
    }
    {
        Capsule cap;cap.timer.add(5,1000);cap.open=true;cap.action(Capsule::More,1000);cap.action(1,1000);
        assert(cap.others.size()==1&&cap.timer.left==60000&&!cap.adding);
        cap.action(Capsule::Turn,1000);assert(cap.timer.left==300000&&cap.others[0].left==60000);
        cap.poll(61500);assert(cap.timer.finished&&cap.rang&&cap.others.size()==1&&!cap.others[0].finished);
        cap.open=true;cap.action(0,61500);assert(cap.timer.active()&&!cap.timer.finished&&cap.others.empty());
        cap.rang=false;cap.poll(400000);assert(cap.timer.finished&&cap.rang);
        cap.action(101,400000);assert(!cap.timer.active()&&!cap.counting());
        cap.action(Capsule::LapToggle,1000);cap.action(Capsule::LapToggle,3500);assert(cap.lap.ms(9000)==2500&&cap.counting());
        cap.action(Capsule::LapToggle,10000);cap.poll(11000);assert(cap.lapText(true)==L"00:03,5");
        cap.action(Capsule::LapReset,11000);assert(!cap.counting());
        vector<BYTE> px(128*128*4);for(size_t i=0;i<px.size();i+=4)if(i%8)px[i+2]=200;
        auto tone=Capsule::toneOf(px);assert((tone>>16)>200&&(tone&0xffff)<0x2020);
        KeyWatch k;HKL ru=(HKL)0x4190419,us=(HKL)0x4090409;
        assert(k.update((HWND)1,ru,false).empty()&&k.update((HWND)2,us,false).empty()&&!k.update((HWND)2,ru,false).empty());
        assert(k.update((HWND)2,ru,true)==L"Caps Lock включён"&&k.update((HWND)2,ru,true).empty());
        NetWatch n;n.take(4294000000u,1000);n.take(1032704,2000);assert(n.speed>1.9e6&&n.speed<2.1e6&&!n.shown());
        n.take(3032704,3000);assert(n.shown()&&n.text()==L"2,0");n.take(3032704,4000);n.take(3032704,5000);assert(!n.shown());
        Transfer d;wstring dir=root+L"\\Загрузки";CreateDirectoryW(dir.c_str(),nullptr);
        auto put=[&](const wchar_t* name,int size){auto f=_wfopen((dir+L"\\"+name).c_str(),L"wb");assert(f);string s(size,'x');fwrite(s.data(),1,s.size(),f);fclose(f);};
        put(L"старый.zip.crdownload",10);d.start(dir);assert(d.update()==Transfer::Nothing&&!d.active);
        put(L"игра.zip.crdownload",5000);d.dirty=true;assert(d.update()==Transfer::Started&&d.size==5000&&d.name==L"игра.zip"&&d.shown());
        put(L"игра.zip.crdownload",9000);assert(d.update()==Transfer::Nothing&&d.size==9000);
        MoveFileW((dir+L"\\игра.zip.crdownload").c_str(),(dir+L"\\игра.zip").c_str());
        assert(d.update()==Transfer::Finished&&d.name==L"игра.zip"&&!d.active);d.stop();
        assert(Transfer::realName(L"Unconfirmed 71.crdownload").empty()&&amount(1250000000)==L"1,2 ГБ"&&amount(35400000)==L"35 МБ");
        puts("PASS several timers, stopwatch, cover colour, language, speed and downloads");
    }
    {
        // Win alone opens the menu, any combination does not.
        WinTap k;const int L=VK_LWIN;
        assert(k.key(L,false,false,0)==WinTap::Mask&&k.key(WinTap::blank,false,false,1)==WinTap::None&&k.key(L,true,false,80)==WinTap::Tap);
        assert(k.key(L,false,false,500)==WinTap::Mask&&k.key(L,false,false,530)==WinTap::None);
        assert(k.key('D',false,false,560)==WinTap::None&&k.key('D',true,false,600)==WinTap::None&&k.key(L,true,false,640)==WinTap::None);
        assert(k.key(L,false,true,900)==WinTap::None&&k.key(L,true,true,950)==WinTap::None);
        // Win+L: the release never came, the next press works again.
        assert(k.key(L,false,false,2000)==WinTap::Mask&&k.key('L',false,false,2050)==WinTap::None);
        assert(k.key(L,false,false,9000)==WinTap::Mask&&k.key(L,true,false,9060)==WinTap::Tap&&k.key(L,true,false,9100)==WinTap::None);
        puts("PASS Win key: single press, repeats, combinations and a lost release");
    }
    {
        prefs={};full=showingClock=false;barLayer.wanted=false;capsule.open=false;barUntil=0;
        auto at=[&](int x,int y){mouse={x,y};barUntil=0;return barWanted(1000);};
        deskFront=true;assert(at(900,700));
        deskFront=false;
        assert(!at(900,700)&&!at(5,0)&&!at(sw-5,0)&&!at(900,20)&&at(sw/2,0));
        barLayer.wanted=true;assert(at(sw/2,30)&&!at(sw/2,80)&&!at(5,10));
        prefs.bar=1;assert(!at(sw-5,0)&&at(sw/2,0));
        startOpen=true;assert(at(900,700));startOpen=false;
        capsule.open=true;assert(at(900,700));prefs.solo=true;assert(!at(900,700));capsule.open=false;
        prefs.panel=false;deskFront=true;assert(!at(sw/2,0));
        // Over a full-screen program only the Win menu brings it.
        prefs={};barLayer.wanted=false;full=true;assert(!at(sw/2,0));launcherLayer.wanted=true;assert(at(900,700));launcherLayer.wanted=false;assert(!at(sw/2,0));full=false;
        prefs={};barLayer.wanted=false;
        capsule.hot=0;islandLayer.wanted=true;capsule.player=false;
        overlayProc(dock,WM_TIMER,11,0);assert(capsule.open&&capsule.player);
        // Leaving closes the panel at once, a slip of a few pixels does not.
        HWND was=exchange(island,HWND(77));
        mouse={sw/2,int((Capsule::bodyH+6)*scale)};overlayProc(dock,WM_TIMER,9,0);assert(capsule.open);
        mouse={sw/2,int((Capsule::bodyH+40)*scale)};overlayProc(dock,WM_TIMER,9,0);assert(!capsule.open);
        island=was;islandLayer.wanted=false;
        prefs.startMenu=prefs.wall=prefs.daylight=false;assert(dayMinute()==-1);
        prefs.save();prefs.load();assert(!prefs.startMenu&&!prefs.wall&&!prefs.daylight);prefs={};
        puts("PASS bar reveal zone, hover expansion and new settings");
    }
    {
        auto pictures=root+L"\\pictures",videos=root+L"\\videos";
        auto put=[](const wstring& file){
            fs::create_directories(fs::path(file).parent_path());
            auto f=_wfopen(file.c_str(),L"wb");assert(f);fputs("x",f);fclose(f);
        };
        put(pictures+L"\\a.jpg");put(pictures+L"\\note.txt");put(pictures+L"\\Screenshots\\s1.PNG");
        put(pictures+L"\\Игра\\2025\\deep.webp");put(pictures+L"\\Пусто\\readme.md");
        put(videos+L"\\Игра\\clip.mp4");put(videos+L"\\film.mkv");
        auto found=Albums::scan({pictures,videos,L"",root+L"\\missing"});
        assert(found.size()==4&&found[0].items.size()==5&&found[1].items.size()==2);
        assert(found[2].title==L"Снимки экрана"&&found[2].items.size()==1&&found[3].title==L"Игра"&&found[3].items.size()==2);
        Space s;s.folders=vector<wstring>(7,root);s.page=AlbumsPage;s.albums.list=found;
        Canvas c(1060,640);auto draw=[&]{c.begin();s.paint(c,1060,640);c.end();};
        draw();assert(s.hit(300,150)==1000);
        s.albumAction(1000);draw();assert(s.albums.album==0&&s.hit(260,120)==1000);
        s.albumAction(1004);draw();assert(s.albums.photo==4&&s.hit(228,32)==390);
        s.albumAction(392);assert(s.albums.photo==4);s.albumAction(391);assert(s.albums.photo==3);
        assert(s.albumKey(VK_ESCAPE)&&s.albums.photo==-1&&s.albumKey(VK_BACK)&&s.albums.album==-1&&!s.albumKey(VK_ESCAPE));
        puts("PASS photo albums: scan, nesting, merge by name, viewer and way back");
    }
    auto path=root+L"\\finish";
    fs::create_directories(path);
    for(auto file:{L"\\item10",L"\\item2"}){
        auto f=_wfopen((path+file).c_str(),L"wb");assert(f);
        fputs("abc",f);fclose(f);
    }
    auto msgWindow=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
    assert(msgWindow);
    Listing work;work.notify=msgWindow;
    for(int n=0;n<500;++n){work.start(n%2?root:root+L"\\missing");if(n%5==0)work.cancel();}
    work.start(path);vector<FileItem> rows;bool failed=true;
    auto end=GetTickCount64()+4000;
    while(work.loading&&GetTickCount64()<end){
        MSG m;
        if(PeekMessageW(&m,msgWindow,WM_APP+21,WM_APP+21,PM_REMOVE))work.receive(rows,failed);
        else Sleep(1);
    }
    assert(!work.loading&&!failed&&rows.size()==2&&rows[0].name==L"item2"&&rows[1].bytes==3);
    DestroyWindow(msgWindow);
    puts("PASS 500 superseded/cancelled asynchronous requests, natural sort and byte count");
    notes::Book db;
    assert(db.load()&&db.folder(L"Дела")&&!db.folder(L"дела"));
    db.add();db.items[0].title=L"Проект";db.items[0].body=L"Текст\n#метка";
    assert(db.save());
    auto lock=CreateFileW(db.path().c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(lock!=INVALID_HANDLE_VALUE);
    db.items[0].title=L"Правка";db.dirty=true;
    assert(!db.save()&&db.failed&&db.dirty);
    assert(db.save(true));
    CloseHandle(lock);
    notes::Book before;assert(before.load()&&before.items[0].title==L"Проект");
    assert(db.save());
    for(int i=0;i<300;i++){
        db.add();db.selected()->title=L"Тест "+to_wstring(i);
        db.selected()->body=i%2?L"#лето":L"#зима";
    }
    assert(db.save());
    notes::Book after;assert(after.load()&&after.items.size()==301);
    after.tag=L"#лето";assert(after.visible().size()==150);
    after.tag.clear();after.query=L"правка";assert(after.visible().size()==1);
    after.query.clear();after.choose();after.toggleTrash();assert(after.visible().size()==300);
    DWORD broken=0;
    assert(notes::atomicWrite(db.path(),&broken,sizeof(broken)));
    assert(!after.load()&&after.items.size()==301);
    {
        // A version 0.6 file: no formatting and no deletion time.
        vector<BYTE> old;
        auto raw=[&](const void* p,size_t n){old.insert(old.end(),(const BYTE*)p,(const BYTE*)p+n);};
        auto num=[&](uint32_t v){raw(&v,4);};
        auto str=[&](const wstring& s){num(s.size());raw(s.data(),s.size()*2);};
        int64_t stamp=1700000000;
        num(0x314e444d);num(2);num(2);str(L"Заметки");str(L"Дела");
        num(0);num(1);raw(&stamp,8);str(L"Старая");str(L"☐  текст");
        num(2);num(0);raw(&stamp,8);str(L"В корзине");str(L"");
        assert(notes::atomicWrite(db.path(),old.data(),old.size()));
        notes::Book v1;assert(v1.load()&&v1.items.size()==2&&v1.items[1].removed>stamp);
        assert(v1.rename(1,L"Работа")&&!v1.rename(1,L"заметки"));
        v1.items[0].rich="{\\rtf1 x}";v1.removeFolder(1);
        assert(v1.folders.size()==1&&v1.items[0].folder==0&&v1.save());
        assert(v1.exportTo(root+L"\\list.md",true));
        notes::Book v2;assert(v2.load()&&v2.items[0].rich=="{\\rtf1 x}"&&!v2.dirty);
        v2.items[1].removed=time(nullptr)-31*86400;v2.dirty=true;assert(v2.save());
        notes::Book v3;assert(v3.load()&&v3.items.size()==1&&v3.items[0].title==L"Старая");
        v3.erase(0);assert(v3.items.size()==1);
        v3.current=0;v3.toggleTrash();v3.emptyTrash();assert(v3.items.empty());
        puts("PASS 0.6 notebook upgrade, folders, 30-day trash and permanent deletion");
    }    puts("PASS 301 notes, Unicode tags, locked file, preserved original, retry and invalid data");
    for(auto& card:cards)card={};
   dockLayer={};barLayer={};tipLayer={};clockLayer={};
}
int main(){
    // Windows reuses process ids, so the id alone may name a folder left by a failed run.
    root=filesystem::current_path().wstring()+L"\\fixtures-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64());
    if(!filesystem::create_directory(root)){puts("FAIL cannot create the fixture folder");return 1;}
    ini=root+L"\\settings.ini";
    CoInitialize(nullptr);startGraphics();
    regression();stopGraphics();CoUninitialize();
    error_code ignored;filesystem::remove_all(root,ignored);
}
