// A real, non-interactive Win32 desktop. Never switch desktops, touch the shell,
// send input to another program, enable startup, or read the user's settings.
#define LOCAL_TEST
#include "ui.cpp"
#include <cassert>
#include <psapi.h>
int startup(){return 0;}
bool setStartup(bool){return false;}
void manage(int){}
int earlyStart(){return 0;}
wstring install(const wstring&,bool,bool){return L"";}wstring uninstall(){return L"";}wstring startedFrom(bool){return L"";}bool sameBuild(const wstring&,const wstring&){return true;}
static void pump(int ms){
    auto until=GetTickCount64()+ms;
    do{
        MSG m;
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        if(WaitForSingleObject(motion::frames.timer,4)==WAIT_OBJECT_0)frame();
    }while(GetTickCount64()<until);
}
static void click(HWND handle,int x,int y){
    SendMessageW(handle,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
    SendMessageW(handle,WM_LBUTTONUP,0,MAKELPARAM(x,y));
}
// A borderless window of another process, the kind Win+D cannot minimise.
static int game(){
    WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"TestGame";
    RegisterClassW(&wc);
    if(!CreateWindowExW(0,L"TestGame",L"",WS_POPUP|WS_VISIBLE,0,0,300,200,nullptr,nullptr,wc.hInstance,nullptr))return 1;
    const auto end=SetTimer(nullptr,0,40000,nullptr); // Windows has timers of its own here
    MSG m;while(GetMessageW(&m,nullptr,0,0)>0){if(m.message==WM_TIMER&&m.wParam==end&&!m.hwnd)break;DispatchMessageW(&m);}
    return 0;
}
static void raisedDesktop(const wstring& desktopName){
    wchar_t exe[MAX_PATH];GetModuleFileNameW(nullptr,exe,MAX_PATH);
    wstring cmd=L"\""+wstring(exe)+L"\" game",where=desktopName;
    STARTUPINFOW si{};si.cb=sizeof(si);si.lpDesktop=where.data();PROCESS_INFORMATION pi{};
    assert(CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi));
    HWND w=nullptr;for(int i=0;i<100&&!w;i++){pump(30);w=FindWindowW(L"TestGame",nullptr);}
    assert(w&&!IsIconic(w));
    HWND desk=layer(L"Test desktop",false);ShowWindow(desk,SW_SHOWNOACTIVATE);
    auto place=[&](bool up){SetWindowPos(up?w:desk,up?desk:w,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);};
    auto settle=[&](bool iconic){for(int i=0;i<60&&bool(IsIconic(w))!=iconic;i++)pump(20);return bool(IsIconic(w))==iconic;};
    ShowDesktop s;
    place(false);s.update(desk,true);pump(60);assert(!IsIconic(w)&&!s.raised);
    place(true);s.update(desk,true);assert(settle(true)&&s.tucked.size()==1);
    s.update(desk,true);assert(s.tucked.size()==1);
    // Something else was opened: the game stays away.
    place(false);s.update(w,false);pump(120);assert(IsIconic(w)&&!s.raised&&s.tucked.empty());
    ShowWindowAsync(w,SW_RESTORE);assert(settle(false));
    // Win+D again: the game comes back.
    place(true);s.update(desk,true);assert(settle(true));
    s.undo=GetTickCount64();place(false);s.update(w,false);assert(settle(false));
    DestroyWindow(desk);TerminateProcess(pi.hProcess,0);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    puts("PASS raised desktop tucks a borderless window, leaves it on open and restores it on Win+D");
}
// The whole interface as a copy for a further monitor: the right half of the screen plays that monitor.
static int extra(wchar_t** v){
    init();root=v[2];ini=root+L"\\settings.ini";stopFile=root+L"\\STOP";logs=root;app=guard=exe=L"";
    stopEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    return ui(wcstoul(v[3],nullptr,10),wcscmp(v[1],L"main")?L" 960 0 960 1080 96":L"");
}
static HANDLE spawn(const wstring& what,const wstring& desktopName){
    wchar_t exe[MAX_PATH];GetModuleFileNameW(nullptr,exe,MAX_PATH);wstring cmd=L"\""+wstring(exe)+L"\" "+what,where=desktopName;
    STARTUPINFOW si{};si.cb=sizeof(si);si.lpDesktop=where.data();PROCESS_INFORMATION pi{};
    assert(CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi));CloseHandle(pi.hThread);return pi.hProcess;
}
static void otherMonitor(const wstring& desktopName){
    const wstring place=root+L"-screen";assert(filesystem::create_directory(place));const wstring file=place+L"\\settings.ini";
    auto put=[&](const wchar_t* key,const wchar_t* value){assert(WritePrivateProfileStringW(L"Dock",key,value,file.c_str()));};
    put(L"Side",L"0");put(L"Capsule",L"2");put(L"WeatherAsked",L"1");put(L"UiSounds",L"0");put(L"Wallpaper",L"0");
    const RECT all{960,0,1920,1080};
    HANDLE owner=spawn(L"game",desktopName);Copies some;some.list.push_back({{960,0,960,1080,96},spawn(L"screen \""+place+L"\" "+to_wstring(GetProcessId(owner)),desktopName)});
    auto& one=some.list[0];HWND d=nullptr;auto until=[&](auto done){for(int i=0;i<400&&!done();i++)pump(40);return done();};
    if(!until([&]{d=Copies::dockOf(one);return d&&IsWindowVisible(d);})){DWORD end=0;GetExitCodeProcess(one.process,&end);printf("the other process: window %d, exit %lx\n",d!=nullptr,end);fflush(stdout);TerminateProcess(one.process,0);TerminateProcess(owner,0);assert(false);}
    assert(!FindWindowW(cls,nullptr));
    auto window=[&](const wchar_t* title)->HWND{for(HWND w=nullptr;(w=FindWindowExW(nullptr,w,L"MacDesktop.Overlay",title));){DWORD pid=0;GetWindowThreadProcessId(w,&pid);if(pid==GetProcessId(one.process))return w;}return nullptr;};
    auto inside=[&](HWND w,int spare){RECT r{};return w&&IsWindowVisible(w)&&GetWindowRect(w,&r)&&r.left>=all.left-spare&&r.right<=all.right+spare&&r.top>=all.top-spare&&r.bottom<=all.bottom+spare;};
    pump(1500);RECT r{};GetWindowRect(d,&r);
    {DWORD end=0;GetExitCodeProcess(one.process,&end);if(end!=STILL_ACTIVE)printf("it has ended: %lx, main %lu\n",end,WaitForSingleObject(owner,0));}
   printf("dock of the other monitor %ld,%ld - %ld,%ld\n",r.left,r.top,r.right,r.bottom);
    assert(inside(d,2)&&abs((r.left+r.right)/2-1440)<=2);
    HWND top=window(L"MacDesktop Panel");GetWindowRect(top,&r);assert(inside(top,2)&&r.left<=962&&r.right>=1918&&r.top<=2);
    // Settings written on one monitor reach the others.
    put(L"Side",L"1");PostMessageW(d,screen::message,screen::Settings,0);
    assert(until([&]{GetWindowRect(d,&r);return r.right>=1900&&r.left>1500;}));
    // A dock of its own: what all monitors have no longer moves it.
    {const wstring mine=place+L"\\screen-00000001";assert(CopyFileW(file.c_str(),(mine+L"-2.ini").c_str(),TRUE));
    assert(WritePrivateProfileStringW(L"Dock",L"Side",L"2",(mine+L"-2.ini").c_str())&&WritePrivateProfileStringW(L"Screen",L"Own",L"4",(mine+L".ini").c_str()));
    PostMessageW(d,screen::message,screen::Settings,0);assert(until([&]{GetWindowRect(d,&r);return r.left<=962&&r.right<1300;}));
    put(L"Side",L"0");PostMessageW(d,screen::message,screen::Settings,0);pump(900);GetWindowRect(d,&r);assert(r.left<=962&&r.right<1300);
    DeleteFileW((mine+L".ini").c_str());put(L"Side",L"1");PostMessageW(d,screen::message,screen::Settings,0);assert(until([&]{GetWindowRect(d,&r);return r.right>=1900&&r.left>1500;}));}
    PostMessageW(d,screen::message,screen::OpenMenu,0);assert(until([&]{return inside(window(L"MacDesktop Start"),2);}));
    struct Memory {DWORD size=sizeof(Memory),faults;SIZE_T a,work,c,d,e,f,page,peak,own;} m;
    if(K32GetProcessMemoryInfo(one.process,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof(m)))printf("memory of that process without a background: %zu MB\n",m.own>>20);
    PostMessageW(d,WM_CLOSE,0,0);DWORD code=0;assert(until([&]{return WaitForSingleObject(one.process,0)==WAIT_OBJECT_0;}));
    GetExitCodeProcess(one.process,&code);assert(code==reopenCode);CloseHandle(one.process);
    // The main process beside a copy: the notes open only in the main one, and its end takes the copy along.
    for(auto key:{L"StartMenu",L"WindowKeys",L"SwitchKey",L"SpaceLook"})put(key,L"0");
    HANDLE first=spawn(L"main \""+place+L"\" "+to_wstring(GetProcessId(owner)),desktopName);HWND md=nullptr;
    assert(until([&]{md=FindWindowW(cls,nullptr);return md&&IsWindowVisible(md);}));
    one.process=spawn(L"screen \""+place+L"\" "+to_wstring(GetProcessId(first)),desktopName);assert(until([&]{d=Copies::dockOf(one);return d&&IsWindowVisible(d);}));
    pump(800);GetWindowRect(md,&r);assert(r.right>=1900); // Side=1 from the shared file
    assert(!FindWindowW(L"MacDesktop.Notes",nullptr));PostMessageW(md,screen::message,screen::OpenNotes,-1);
    assert(until([&]{HWND w=FindWindowW(L"MacDesktop.Notes",nullptr);return w&&IsWindowVisible(w);}));
    PostMessageW(d,screen::message,screen::Files,0);PostMessageW(md,screen::message,screen::Files,0);pump(900);
    assert(WaitForSingleObject(first,0)==WAIT_TIMEOUT&&WaitForSingleObject(one.process,0)==WAIT_TIMEOUT);
    PostMessageW(md,screen::message,screen::Restart,0);
    assert(until([&]{return WaitForSingleObject(first,0)==WAIT_OBJECT_0&&WaitForSingleObject(one.process,0)==WAIT_OBJECT_0;}));
    GetExitCodeProcess(first,&code);assert(code==reopenCode);CloseHandle(first);CloseHandle(one.process);
    // Without the main process a copy leaves on its own.
    one.process=spawn(L"screen \""+place+L"\" "+to_wstring(GetProcessId(owner)),desktopName);assert(until([&]{return Copies::dockOf(one)!=nullptr;}));
    TerminateProcess(owner,0);CloseHandle(owner);assert(until([&]{return WaitForSingleObject(one.process,0)==WAIT_OBJECT_0;}));
    GetExitCodeProcess(one.process,&code);assert(code==0);CloseHandle(one.process);filesystem::remove_all(place);
    // Which window is in front on which monitor.
    WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"TestSides";RegisterClassW(&wc);
    auto make=[&](int x,int w,int h){return CreateWindowExW(0,L"TestSides",L"Окно",WS_POPUP|WS_VISIBLE,x,0,w,h,nullptr,nullptr,wc.hInstance,nullptr);};
    HWND left=make(100,500,400),right=make(960,960,1080);const int w0=sw;
    screen::second=true;screen::here={960,0,960,1080,96};sw=960;
    assert(screen::mine(right)&&!screen::mine(left)&&frontHere(left)==right&&frontHere(right)==right&&programWindow(right)&&!programWindow(left));
    assert(covers(right,all)&&!covers(left,all)&&!covers(right,{0,0,1920,1080}));
    DestroyWindow(right);assert(frontHere(left)==GetShellWindow());
    // Settings of its own: only the chosen group leaves the common file.
    const Pref before=prefs;const wstring wasIni=ini;ini=place+L"-own.ini";const int w1=sw,h1=sh,low=usableBottom;const float s0=scale,s1=widgetScale;
    prefs=Pref{};prefs.side=1;prefs.widgetOn[SunW]=false;prefs.save();const auto key=screen::key();
    assert(!screen::own(key)&&screen::setOwn(key,screen::OwnWidgets,true)&&screen::own(key)==1);
    prefs=Pref{};prefs.load();assert(prefs.own==1&&prefs.side==1);prefs.widgetOn[SunW]=true;prefs.widgetX[MonthW]=7000;prefs.side=2;prefs.backdrop=1;prefs.save();
    prefs=Pref{};prefs.load();assert(prefs.widgetOn[SunW]&&prefs.widgetX[MonthW]==7000&&prefs.side==2);
    screen::second=false;prefs=Pref{};prefs.load();assert(!prefs.own&&!prefs.widgetOn[SunW]&&prefs.widgetX[MonthW]==-1&&prefs.side==2&&prefs.backdrop==1);
    screen::second=true;assert(screen::setOwn(key,screen::OwnWidgets,false));prefs=Pref{};prefs.load();assert(!prefs.own&&!prefs.widgetOn[SunW]);
    assert(screen::setOwn(key,screen::OwnWidgets,true));prefs=Pref{};prefs.load();assert(prefs.widgetOn[SunW]); // switched on again: the old arrangement is back
    // On smaller monitors every widget stays on the screen, off the others and off the dock.
    for(POINT size:{POINT{1366,768},{1280,720},{1024,768},{1080,1920},{800,600}})for(int side=0;side<3;side++){
        prefs=Pref{};prefs.side=side;for(int i=0;i<10;i++)prefs.widgetOn[i]=true;prefs.widgetSize[HoursW]=2;for(int i:{NoteW,TodoW,HoursW})prefs.widgetX[i]=prefs.widgetY[i]=5000;
        screen::here={1920,0,size.x,size.y,96};sw=size.x;sh=usableBottom=size.y;scale=1;roomScale=min({screen::relative(),sw/530.f,sh/560.f});
        layout.fit(sw,sh,sh,1);vector<Box> all{{layout.x+layout.base.x,layout.y+layout.base.y,layout.base.w,layout.base.h}};
        for(int i=0;i<WidgetKinds;i++)if(widgetShown(i)){
            auto p=widgetSpot(i);auto a=cardBox(i,p.x,p.y);assert(a.x>=0&&a.y>=minY()&&a.x+a.w<=sw&&a.y+a.h<=sh);
            for(auto& b:all)assert(a.x+a.w<=b.x+1||b.x+b.w<=a.x+1||a.y+a.h<=b.y+1||b.y+b.h<=a.y+1);
            all.push_back(a);
        }
    }
    DeleteFileW(ini.c_str());
    DeleteFileW(screen::ownFile(key).c_str());DeleteFileW(screen::ownFile(key,0).c_str());
    ini=wasIni;prefs=before;sw=w1;sh=h1;usableBottom=low;scale=s0;widgetScale=s1;layout.fit(sw,sh,usableBottom,scale);screen::here={960,0,960,1080,96};
    RECT under=screen::around(POINT{10,10});assert(under.left==0&&under.right==960);
    screen::second=false;screen::here={};sw=w0;assert(frontHere(left)==left);
    // The moving background stops only when nothing of it is left to see.
    assert(programWindow(left)&&wallSeen());
    {HWND a=make(0,960,1080);assert(wallSeen());HWND b=make(960,960,1080);assert(!wallSeen());ShowWindow(b,SW_HIDE);assert(wallSeen());DestroyWindow(b);DestroyWindow(a);}
    DestroyWindow(left);
    puts("PASS a further monitor: its own dock, bar and menu, shared settings, leaving with the main process");
}
static void run(){
    CoInitialize(nullptr);startGraphics();defaultOrder();GetLocalTime(&today);
    root=filesystem::current_path().wstring()+L"\\build\\windows-"+to_wstring(GetCurrentProcessId());
    assert(filesystem::create_directory(root));
    ini=root+L"\\settings.ini";
    sw=1920;sh=usableBottom=1080;scale=1;motion::frames.init();
    assert(motion::frames.timer);
    WNDCLASSW wc{};wc.lpfnWndProc=overlayProc;wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"MacDesktop.Overlay";wc.hCursor=LoadCursorW(nullptr,IDC_HAND);
    assert(RegisterClassW(&wc));
    bar=layer(L"Test Panel");popup=layer(L"Test Quick",true,false);
    island=layer(L"Test Capsule",true,false);
    assert(bar&&popup&&island);
    for(int i=0;i<3;i++){widgets[i]=layer(L"Test widget",false);assert(widgets[i]);}
    ready=true;paintBar();
    barLayer.aim(true,0);barLayer.present(motion::now());
    paintCapsule(motion::now());pump(520);
    assert(IsWindowVisible(island)&&IsWindowVisible(bar));
    assert(capsule.hit(350,20)==0);
    auto barClick=[](int id){
        for(auto [b,button]:barAreas)if(button==id){
            click(bar,int(b.x+b.w/2),int(b.y+b.h/2));return;
        }
        assert(false);
    };
    barClick(8);pump(340);
    assert(IsWindowVisible(popup)&&quick.search&&quickLayer.wanted);
    SendMessageW(popup,WM_KEYDOWN,VK_DOWN,0);
    assert(quick.selected==1);
    for(int j=0;j<4;j++)SendMessageW(popup,WM_MOUSEWHEEL,MAKEWPARAM(0,-30),0);
    assert(quick.selected==2);
    SendMessageW(popup,WM_CHAR,VK_TAB,0);assert(quick.selected==2);
    for(wchar_t ch:wstring(L"файл"))SendMessageW(popup,WM_CHAR,ch,0);
    assert(quick.matches.size()==3&&quick.matches[0]==Files&&quick.found.back().kind==Found::Web);
    SendMessageW(popup,WM_KEYDOWN,VK_ESCAPE,0);pump(300);
    assert(!IsWindowVisible(popup));
    puts("PASS native search, navigation, Cyrillic filter and Esc");
    paintWidgets();cards[2].aim(true,0);cards[2].present(motion::now());
    auto art=widgets[2];
    auto x=cards[2].x,y=cards[2].y;
    SendMessageW(art,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(40,40));
    SendMessageW(art,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(150,130));
    SendMessageW(art,WM_LBUTTONUP,0,MAKELPARAM(40,40));
    assert(cards[2].x==x+110&&cards[2].y==y+90&&prefs.art==0);
    prefs.load();assert(prefs.widgetX[2]>0&&prefs.widgetY[2]>0);
    click(art,40,40);pump(510);assert(prefs.art==1);
    puts("PASS native widget capture, drag, persisted position and image switch");
    barClick(7);pump(350);
    assert(IsWindowVisible(popup)&&!quick.search);
    {auto b=quick.timerBox();click(popup,int(b.x+20),int(b.y+20));}pump(700);
    assert(!IsWindowVisible(popup)&&capsule.open&&capsule.hit(223,118)==1);
    SendMessageW(island,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(223,118));
    SendMessageW(island,WM_ACTIVATE,WA_INACTIVE,0);
    SendMessageW(island,WM_LBUTTONUP,0,MAKELPARAM(223,118));
    assert(!capsule.timer.active()&&!capsule.open);
    openTimer();pump(650);
    click(island,223,118);pump(650);
    assert(!capsule.open&&capsule.timer.active()&&capsule.timer.seconds()>57);
    click(island,350,20);pump(650);
    assert(capsule.open&&capsule.player&&capsule.hit(631,70)==Capsule::ShowTimer);
    click(island,631,70);pump(650);
    assert(capsule.open&&!capsule.player&&capsule.hit(248,118)==100);
    click(island,248,118);assert(capsule.timer.paused);
    click(island,458,118);assert(!capsule.timer.active());
    SendMessageW(island,WM_KEYDOWN,VK_ESCAPE,0);pump(660);assert(!capsule.open);
    {
        // A tile is a button, but a dragged tile changes its place.
        showQuick(false);auto from=Quick::tileBox(2),to=Quick::tileBox(4);bool dark=prefs.dark;int first=prefs.tile[2];
        SendMessageW(popup,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(int(from.x+20),int(from.y+20)));
        SendMessageW(popup,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(int(to.x+20),int(to.y+20)));
        assert(quick.carrying&&prefs.tile[4]==first&&prefs.tile[2]==3&&prefs.tile[3]==4);
        SendMessageW(popup,WM_LBUTTONUP,0,MAKELPARAM(int(to.x+20),int(to.y+20)));
        assert(prefs.dark==dark&&!quick.carrying);prefs.load();assert(prefs.tile[4]==first);
        click(popup,int(to.x+20),int(to.y+20));assert(prefs.dark!=dark&&quickLayer.wanted);
        click(popup,int(to.x+20),int(to.y+20));assert(prefs.dark==dark);prefs.resetTiles();
        showQuick(false,Quick::Month);assert(quickLayer.wanted&&quick.page==Quick::Month);
        SendMessageW(popup,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),0);assert(quick.shift==-1);
        SendMessageW(popup,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),0);assert(quick.shift==0);
        click(popup,340,44);assert(quick.shift==1);click(popup,250,44);assert(quick.shift==0);
        SendMessageW(popup,WM_KEYDOWN,VK_ESCAPE,0);pump(300);assert(!IsWindowVisible(popup));
        capsule.notice.clear();puts("PASS control centre tiles and calendar");
    }
    {
        // The tray: a program shows an icon, renames it, hears a click and takes the icon away.
        static UINT heard=0;static vector<UINT> events;heard=RegisterWindowMessageW(L"MacDesktop.TestTray");
        WNDCLASSW tc{};tc.hInstance=GetModuleHandleW(nullptr);tc.lpszClassName=L"TestTray";
        tc.lpfnWndProc=[](HWND w,UINT m,WPARAM a,LPARAM b)->LRESULT{if(m==heard)events.push_back(UINT(b));return DefWindowProcW(w,m,a,b);};RegisterClassW(&tc);
        HWND owner=CreateWindowExW(0,tc.lpszClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,tc.hInstance,nullptr);
        assert(owner&&!explorerTray());traybox::sync(true,nullptr,0);
        assert(traybox::window&&FindWindowW(L"Shell_TrayWnd",nullptr)==traybox::window&&!explorerTray());
        NOTIFYICONDATAW n{sizeof(n)};n.hWnd=owner;n.uID=5;n.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;n.uCallbackMessage=heard;n.hIcon=LoadIconW(nullptr,IDI_WARNING);wcscpy(n.szTip,L"Первый");
        assert(Shell_NotifyIconW(NIM_ADD,&n));auto icons=traybox::shown();
        assert(icons.size()==1&&icons[0].tip==L"Первый"&&icons[0].pic->w>=16&&icons[0].id==5&&icons[0].w==owner);
        wcscpy(n.szTip,L"Второй");n.uFlags=NIF_TIP;assert(Shell_NotifyIconW(NIM_MODIFY,&n));icons=traybox::shown();assert(icons[0].tip==L"Второй"&&icons[0].pic);
        traybox::click(icons[0],false,false,{10,10});traybox::click(icons[0],true,false,{10,10});pump(80);
        assert(count(events.begin(),events.end(),UINT(WM_LBUTTONUP))==1&&count(events.begin(),events.end(),UINT(WM_RBUTTONUP))==1);
        showQuick(false,Quick::Tray);assert(quickLayer.wanted&&quick.trayItems.size()==1&&quick.hit(50,85)==Quick::TrayItem);closeQuick(true);
        assert(Shell_NotifyIconW(NIM_DELETE,&n)&&traybox::shown().empty());
        n.uFlags=NIF_ICON|NIF_MESSAGE;assert(Shell_NotifyIconW(NIM_ADD,&n));DestroyWindow(owner);assert(traybox::shown().empty()); // closed without a goodbye
        traybox::sync(false,nullptr,0);assert(!FindWindowW(L"Shell_TrayWnd",nullptr));
        puts("PASS tray: add, rename, click, delete, closed program, and our window leaves");
    }
    {
        // A Windows that cannot leave us out of a picture of the screen: the dock never photographs itself.
        dock=layer(L"Test Dock");canLeaveOut=false;auto wasFront=deskFront;deskFront=false;
        auto s=make_shared<wallpaper::State>();s->w=sw;s->h=sh;s->image=make_unique<Canvas>(sw,sh);
        auto px=static_cast<uint32_t*>(s->image->pixels);fill(px,px+size_t(sw)*sh,0xff123456);wallpaper::state=s;
        assert(openingShot(barPlace())->px[0]==0xff123456);prefs.panel=true;barShot.reset();lookUnder();
        wallpaper::state.reset();assert(!openingShot(barPlace()));lookUnder();assert(!barShot&&!dockShot);
        canLeaveOut=windowsBuild()>=19041;deskFront=wasFront;DestroyWindow(dock);dock=nullptr;
        puts("PASS old Windows: glass shows our own background or stays plain");
    }
    {
        // Behind a window the widgets are pale, under the pointer and on the desktop bright.
        deskChosen=false;calmCards();pump(400);assert(cards[0].quiet.value(motion::now())==1&&!cards[0].faint);
        cards[0].lift(true);calmCards();pump(400);assert(cards[0].quiet.value(motion::now())==0&&cards[1].quiet.to==1);cards[0].lift(false);
        deskChosen=true;calmCards();pump(400);assert(cards[1].quiet.value(motion::now())==0);
        // The stack turns over under the wheel.
        const bool made=!dock;if(made)dock=layer(L"Test Dock");
        prefs.on[StackCards]=true;for(int i=0;i<2;i++){cards[i].aim(i==0,0);cards[i].present(motion::now());}
        assert(IsWindowVisible(widgets[0])&&!IsWindowVisible(widgets[1]));
        SendMessageW(widgets[0],WM_MOUSEWHEEL,MAKEWPARAM(0,-120),0);pump(500);assert(stackTop()==WeatherW&&!IsWindowVisible(widgets[0])&&IsWindowVisible(widgets[1]));
        SendMessageW(widgets[1],WM_MOUSEWHEEL,MAKEWPARAM(0,120),0);pump(500);assert(stackTop()==MonthW&&IsWindowVisible(widgets[0]));
        KillTimer(dock,22);prefs.on[StackCards]=false;prefs.stackTop=0;if(made){DestroyWindow(dock);dock=nullptr;}
        puts("PASS pale widgets and the stack under the wheel");
    }
    {
        // The player covers the screen, hides the bar and goes away with Esc and with its button.
        const bool made=!dock;if(made)dock=layer(L"Test Dock");
        const bool wasFull=full;
        showPlayer();pump(500);assert(IsWindowVisible(playerWindow)&&!barLayer.wanted&&!IsWindowVisible(island)&&playerLayer.image->width==sw);
        updateWindows();assert(full==wasFull);
        SendMessageW(playerWindow,WM_KEYDOWN,VK_ESCAPE,0);pump(500);assert(!IsWindowVisible(playerWindow)&&!playerLayer.image&&stage.mist.empty());
        showPlayer();pump(400);const float k=min(sw/1200.f,sh/800.f);click(playerWindow,int(sw-44*k),int(44*k));pump(500);assert(!IsWindowVisible(playerWindow));
        KillTimer(dock,15);barLayer.aim(true,0);barLayer.present(motion::now());if(made){DestroyWindow(dock);dock=nullptr;}
        puts("PASS full-screen player opens, hides the bar and closes");
    }
    puts("PASS native controls, timer preset, expand, pause, reset and Esc");
    for(int n=0;n<30;++n){
        showQuick(true);SendMessageW(popup,WM_KEYDOWN,VK_ESCAPE,0);
    }
    pump(350);assert(!IsWindowVisible(popup));
    prefs.capsule=1;paintCapsule(motion::now());pump(300);assert(!IsWindowVisible(island));
    capsule.report(L"Тёмная тема",0xe708,0xffffff,motion::now());paintCapsule(motion::now());pump(300);
    assert(IsWindowVisible(island));full=true;paintCapsule(motion::now());assert(!IsWindowVisible(island));
    prefs.capsule=0;prefs.islandFull=true;paintCapsule(motion::now());pump(300);assert(IsWindowVisible(island));
    prefs.islandFull=false;paintCapsule(motion::now());assert(!IsWindowVisible(island));
    full=false;barLayer.wanted=false;capsule.notice.clear();paintCapsule(motion::now());pump(300);assert(!IsWindowVisible(island));
    prefs.solo=true;paintCapsule(motion::now());pump(300);assert(IsWindowVisible(island));
    // The second circle shows the weather next to the capsule.
    meteo::city=L"Город";meteo::current.code=3;capsule.changed=true;paintCapsule(motion::now());pump(300);
    assert(capsule.hit(350+44+20,22)==Capsule::Side&&capsule.hit(350,20)==0);
    meteo::city.clear();meteo::current={};prefs.solo=false;barLayer.wanted=true;
    {
        const bool panel=exchange(prefs.panel,true);full=true;barLayer.cancel();revealBar(motion::now());pump(60);assert(!IsWindowVisible(bar));
        launcherLayer.wanted=true;revealBar(motion::now());pump(400);assert(IsWindowVisible(bar)&&barLayer.wanted);
        launcherLayer.wanted=false;revealBar(motion::now());pump(400);assert(!IsWindowVisible(bar)&&!barLayer.wanted);
        full=false;prefs.panel=panel;barLayer.wanted=true;
    }
    puts("PASS capsule on its own, over a full-screen program and with the second circle");
    {
        arrangeWindow=layer(L"Test Arrange",true,false);settings=layer(L"Test Settings",false);dock=layer(L"Test Dock");
        prefs.resetPosition();stopEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        startArrange();pump(500);assert(arranging&&IsWindowVisible(arrangeWindow));
        assert(above(widgets[0],arrangeWindow)&&above(widgets[2],arrangeWindow));
        auto drag=[&]{
            SendMessageW(widgets[0],WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(40,40));
            SendMessageW(widgets[0],WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(740,440));
            SendMessageW(widgets[0],WM_LBUTTONUP,0,MAKELPARAM(40,40));
        };
        drag();assert(plan.changed&&prefs.widgetX[0]==-1&&cards[0].x>600);
        SendMessageW(arrangeWindow,WM_KEYDOWN,VK_ESCAPE,0);pump(700);
        assert(!arranging&&!IsWindowVisible(arrangeWindow)&&prefs.widgetX[0]==-1&&cards[0].x<20);
        startArrange();pump(300);drag();
        auto b=ArrangePanel::button(0,sw,sh);
        SendMessageW(arrangeWindow,WM_LBUTTONUP,0,MAKELPARAM(int(b.x+20),int(b.y+20)));pump(600);
        assert(!arranging&&prefs.widgetX[0]>0&&cards[0].x>600);
        // The greeting: written on its own, gone after a key or a click, and nothing of it stays.
        for(int way=0;way<2;way++){
            prefs.greeted=false;startHello();assert(prefs.greeted&&greeting&&IsWindowVisible(helloBack)&&above(helloFront,helloBack));showLauncher();assert(!launcherLayer.wanted);
            pump(900);assert(greeting);
            if(way)SendMessageW(helloFront,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(5,5));else SendMessageW(helloBack,WM_KEYDOWN,VK_SPACE,0);
            assert(!greeting);pump(900);assert(!helloBack&&!helloFront&&!helloWall.image&&!helloWord.image);
        }
        startHello();endHello(true);pump(60);assert(!greeting&&!helloBack);
        prefs.resetPosition();arrangeLayer={};dockLayer={};CloseHandle(stopEvent);stopEvent=nullptr;
        DestroyWindow(arrangeWindow);DestroyWindow(settings);DestroyWindow(dock);arrangeWindow=settings=dock=nullptr;
        puts("PASS widget editor on the desktop: drag, Esc and save");
    }
    {
        // The pictures above the dock: choose a window, close another, disappear.
        HWND one=layer(L"Окно 1",false),two=layer(L"Окно 2",false),chosen=nullptr;
        peek.open=[&](HWND w){chosen=w;};
        assert(peek.show(Web,{one,two},{900,900},0,1,1920,1080)&&IsWindowVisible(peek.w)&&peek.list.size()==2);
        auto cell=Peek::cell(1);assert(peek.hit(cell.x+40,cell.y+80)==1&&peek.hit(cell.x+cell.w-8,cell.y+8)==101);
        click(peek.w,int(cell.x+40),int(cell.y+80));assert(chosen==two&&peek.item<0&&!IsWindowVisible(peek.w));
        DestroyWindow(one);assert(peek.show(Web,{one,two},{5,900},0,1,1920,1080)&&peek.list.size()==1);
        peek.hide();DestroyWindow(two);assert(!peek.show(Web,{one,two},{5,900},0,1,1920,1080));
        puts("PASS window pictures: choose, closed windows and hiding");
    }
    puts("PASS 30 rapid popup reversals, event-only mode and fullscreen suppression");
    full=false;prefs.capsule=0;
    auto& n=notes::window;n.show();pump(210);
    assert(n.w&&IsWindowVisible(n.w)&&n.book.items.empty());
    n.action(12);SetWindowTextW(n.folderInput,L"Идеи");n.submitFolder();pump(100);
    assert(n.book.folders.size()==2&&n.book.group==1);
    n.action(20);
    SendMessageW(n.heading,EM_REPLACESEL,TRUE,(LPARAM)L"Поездка в горы");
    SendMessageW(n.text,EM_REPLACESEL,TRUE,(LPARAM)L"Проверить маршрут\r\nВзять с собой карту\r\n\r\n#поездка");
    SendMessageW(n.text,EM_SETSEL,0,0);n.action(24);n.action(22);pump(750);
    assert(n.book.current==0&&n.book.items[0].body.starts_with(L"☐")&&n.book.items[0].pinned);
    assert(!n.book.dirty&&exists(notes::Book::path()));
    assert(n.book.exportTo(root+L"\\test.md",true));
    {
        auto& c=*n.image;
        Canvas copy(c.width,c.height);
        BitBlt(copy.dc,0,0,c.width,c.height,c.dc,0,0,SRCCOPY);
        for(auto child:{n.heading,n.text,n.findBox}){
            RECT r{};GetWindowRect(child,&r);MapWindowPoints(nullptr,n.w,(POINT*)&r,2);
            int state=SaveDC(copy.dc);SetViewportOrgEx(copy.dc,r.left,r.top,nullptr);
            SendMessageW(child,WM_PRINT,(WPARAM)copy.dc,PRF_CLIENT|PRF_ERASEBKGND|PRF_NONCLIENT);
            RestoreDC(copy.dc,state);
        }
        GdiFlush();
        DWORD* data=(DWORD*)copy.pixels;
        for(int j=0;j<c.width*c.height;j++)data[j]|=0xff000000;
        copy.save((root+L"\\editor.png").c_str());
    }
    n.action(21);assert(n.book.items[0].trash&&n.book.current==-1);
    n.action(11);assert(n.book.current==0);
    n.action(21);n.action(10);
    n.action(20);SendMessageW(n.heading,EM_REPLACESEL,TRUE,(LPARAM)L"Книги");
    n.action(1);pump(70);assert(!n.w);
    n.show();pump(220);
    assert(n.book.items.size()==2&&n.book.current==0&&n.book.items[0].title==L"Поездка в горы");
    SetWindowTextW(n.findBox,L"книги");pump(120);assert(n.book.current==1);
    n.action(10);pump(150);n.action(200);assert(n.book.current==0&&n.book.tag==L"#поездка");
    n.action(10);n.action(20);pump(50);
    auto body=[&]{return n.raw();};
    auto press=[&](WPARAM key){MSG m{n.text,WM_KEYDOWN,key};return n.keys(m);};
    n.action(24);SendMessageW(n.text,EM_REPLACESEL,TRUE,(LPARAM)L"хлеб");
    assert(body()==L"☐  хлеб"&&press(VK_RETURN)&&body()==L"☐  хлеб\r☐  ");
    assert(press(VK_RETURN)&&body()==L"☐  хлеб\r"&&!press(VK_RETURN));
    n.put(0,int(body().size()),L"•  a\r•  ");
    assert(press(VK_BACK)&&body()==L"•  a\r");
    n.put(0,int(body().size()),L"☐  один\r☐  два");pump(60);
    POINTL spot{};SendMessageW(n.text,EM_POSFROMCHAR,(WPARAM)&spot,8);
    assert(n.markerAt({spot.x+4,spot.y+8})==8&&n.markerAt({spot.x+90,spot.y+8})==-1);
    n.light({spot.x+4,spot.y+8});assert(!IsRectEmpty(&n.lit));n.light({-1000,-1000});assert(IsRectEmpty(&n.lit));
    click(n.text,spot.x+4,spot.y+8);assert(body()==L"☐  один\r☑  два");
    {
        // The box is larger than the text, and what is typed after it stays normal.
        CHARFORMAT2W f{};f.cbSize=sizeof(f);n.select(8,9);SendMessageW(n.text,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&f);assert(f.yHeight==300);
        n.select(11,13);SendMessageW(n.text,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&f);assert(f.yHeight==240);
    }
    n.select(3,7);n.action(40);
    assert(n.save()&&!n.book.selected()->rich.empty());
    int kept=n.book.current;auto rich=n.book.items[kept].rich;
    assert(rich.find("\\strike")!=string::npos&&rich.find("\\b")!=string::npos);
    for(int i=0;i<4;i++){
        n.action(1000+(kept?0:1));n.action(1000+kept);
        assert(body()==L"☐  один\r☑  два"&&n.book.selected()->body==L"☐  один\r\n☑  два");
        n.touch();assert(n.save());
    }
    CHARFORMAT2W style{};style.cbSize=sizeof(style);n.select(4,6);
    SendMessageW(n.text,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&style);assert(style.dwEffects&CFE_BOLD);
    n.select(12,13);SendMessageW(n.text,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&style);
    assert((style.dwEffects&CFE_STRIKEOUT)&&!(style.dwEffects&CFE_BOLD));
    {
        auto& c=*n.image;Canvas copy(c.width,c.height);BitBlt(copy.dc,0,0,c.width,c.height,c.dc,0,0,SRCCOPY);
        RECT r{};GetWindowRect(n.text,&r);MapWindowPoints(nullptr,n.w,(POINT*)&r,2);
        int state=SaveDC(copy.dc);SetViewportOrgEx(copy.dc,r.left,r.top,nullptr);
        SendMessageW(n.text,WM_PRINT,(WPARAM)copy.dc,PRF_CLIENT|PRF_ERASEBKGND);RestoreDC(copy.dc,state);GdiFlush();
        for(int j=0;j<c.width*c.height;j++)((DWORD*)copy.pixels)[j]|=0xff000000;
        copy.save((root+L"\\checklist.png").c_str());
    }
    n.action(1);pump(50);
    puts("PASS checklist clicks, list continuation, formatting round trip and reopen");
    puts("PASS native notebook editor, autosave, search, tag, checklist, pin, trash, restore and reopen");
    {
        auto& c=calc::window;c.show();pump(80);assert(c.w&&IsWindowVisible(c.w)&&c.image);
        // Any open window counts as a program over the desktop, our own layers and minimised windows do not.
        assert(programWindow(c.w)&&programOver(GetShellWindow())&&!programWindow(bar));
        ShowWindow(c.w,SW_MINIMIZE);assert(!programWindow(c.w));c.show();pump(80);assert(programWindow(c.w)&&c.image);
        RECT r{};GetClientRect(c.w,&r);assert(r.right==lround(c.width*c.k)&&r.bottom>0);
        auto tap=[&](int row,int col){auto b=calc::Window::button(row,col);click(c.w,int((b.x+31)*c.k),int((b.y+31)*c.k));};
        tap(1,2);tap(1,3);tap(2,1);tap(4,3);assert(c.sum.shown()==L"45");
        for(wchar_t ch:wstring(L"-5\r"))SendMessageW(c.w,WM_CHAR,ch,0);
        assert(c.sum.shown()==L"40"&&c.flash==calc::Equal);pump(200);assert(c.flash==-1);
        // The history: open, take a result, leave with Esc, survive closing, clear.
        auto list=[&]{click(c.w,int(20*c.k),int(52*c.k));};
        assert(c.past.size()==2&&c.past[0].second==40&&c.past[1].first==L"9×5");
        list();assert(c.listing);click(c.w,int(145*c.k),int((c.row(1).y+20)*c.k));assert(!c.listing&&c.sum.shown()==L"45");
        list();SendMessageW(c.w,WM_CHAR,27,0);assert(!c.listing&&c.sum.shown()==L"45");
        SendMessageW(c.w,WM_CLOSE,0,0);assert(!c.w&&c.past.size()==2);c.show();pump(60);
        c.act(calc::Forget);assert(c.past.empty());
        for(wchar_t ch:wstring(L"40"))SendMessageW(c.w,WM_CHAR,ch,0);
        // A press that is dragged off the button does nothing.
        auto b=calc::Window::button(1,0);
        SendMessageW(c.w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(int((b.x+31)*c.k),int((b.y+31)*c.k)));
        SendMessageW(c.w,WM_LBUTTONUP,0,MAKELPARAM(2,2));assert(c.sum.shown()==L"40"&&c.held==-1);
        SendMessageW(c.w,WM_CHAR,27,0);assert(c.sum.shown()==L"0");
        SendMessageW(c.w,WM_CHAR,23,0);assert(!c.w&&!c.image);
        c.show();assert(c.w);click(c.w,int(23*c.k),int(22*c.k));assert(!c.w);
        puts("PASS calculator window: mouse, keyboard, cancelled press, Ctrl+W and the red button");
    }
    Track sample;sample.title=L"Demo";sample.artist=L"Artist";sample.playing=true;
    sample.toggle=sample.previous=sample.next=true;sample.duration=70;
    sample.sampled=GetTickCount64();capsule.setTrack(sample);
    openTimer(true);pump(620);
    assert(capsule.player&&capsule.hit(270,120)==transport::Toggle);
    capsule.setTrack({});pump(620);assert(capsule.open&&capsule.hit(270,120)==-1);
    SendMessageW(island,WM_KEYDOWN,VK_ESCAPE,0);pump(400);assert(!capsule.open);
    startPanel=layer(L"Test Start",true,false);
    layout.fit(sw,sh,usableBottom,scale);
    launcher.apps={{L"Калькулятор",L"a"},{L"Paint",L"b"},{L"Мой Paint",L"c"}};launcher.shared->running=true;
    showLauncher();pump(300);
    assert(launcherLayer.wanted&&IsWindowVisible(startPanel)&&launcher.view.size()==3&&launcher.selected==-1);
    // A click on the search line brings the caret, the cross clears the line.
    auto tap=[&](float x,float y){SendMessageW(startPanel,WM_LBUTTONUP,0,MAKELPARAM(int(x*startScale),int(y*startScale)));};
    assert(!launcher.typing);tap(Launcher::width/2,52);assert(launcher.typing&&launcherLayer.wanted);
    SendMessageW(startPanel,WM_CHAR,L'm',0);tap(Launcher::width/2+187,52);assert(launcher.query.empty()&&launcher.typing&&launcher.view.size()==3);
    for(wchar_t ch:wstring(L"paint"))SendMessageW(startPanel,WM_CHAR,ch,0);
    assert(launcher.view==vector<int>({1,2})&&launcher.selected==0);
    SendMessageW(startPanel,WM_KEYDOWN,VK_RIGHT,0);assert(launcher.selected==1);
    SendMessageW(startPanel,WM_KEYDOWN,VK_ESCAPE,0);assert(launcherLayer.wanted&&launcher.query.empty());
    SendMessageW(startPanel,WM_KEYDOWN,VK_ESCAPE,0);pump(300);
    assert(!launcherLayer.wanted&&!IsWindowVisible(startPanel));
    // Over a full-screen game the menu opens too and stays until it is closed.
    full=true;showLauncher();pump(300);
    assert(launcherLayer.wanted&&IsWindowVisible(startPanel)&&!launcherLayer.dirty);
    SendMessageW(startPanel,WM_KEYDOWN,VK_ESCAPE,0);pump(300);assert(!IsWindowVisible(startPanel));full=false;
    launcherLayer={};DestroyWindow(startPanel);startPanel=nullptr;
    puts("PASS program menu: search order, keyboard, Esc and full-screen game");
    {
        stopEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        static vector<pair<UINT,WPARAM>> script;static size_t at;static LPARAM spot;
        menu::frame=[]{
            frame();motion::frames.request();
            if(at<script.size()){auto [msg,key]=script[at++];PostMessageW(menu::Modal::open->w,msg,key,spot);}
        };
        auto choose=[&](vector<pair<UINT,WPARAM>> steps,LPARAM point=0){
            HMENU m=CreatePopupMenu();
            menu::add(m,1,L"Первый\tCtrl+1",0xe713);separator(m);
            menu::add(m,2,L"Недоступный",0,MF_GRAYED);menu::add(m,3,L"Третий",0,MF_CHECKED);
            script=move(steps);at=0;spot=point;motion::frames.request();
            int id=menu::track(m,500,300);DestroyMenu(m);assert(!menu::Modal::open);return id;
        };
        const UINT key=WM_KEYDOWN;
        assert(choose({{key,VK_DOWN},{key,VK_DOWN},{key,VK_RETURN}})==3);
        assert(choose({{key,VK_UP},{key,VK_UP},{key,VK_RETURN}})==1);
        assert(choose({{key,VK_DOWN},{key,VK_ESCAPE}})==0);
        assert(choose({{WM_LBUTTONDOWN,0}},MAKELPARAM(4,4))==0);
        float k=menu::scaleNow();
        LPARAM third=MAKELPARAM(int(60*k),int((16+6+31+11+31+15)*k)),gray=MAKELPARAM(int(60*k),int((16+6+31+11+15)*k));
        assert(choose({{WM_LBUTTONDOWN,0},{WM_LBUTTONUP,0}},third)==3);
        assert(choose({{WM_LBUTTONUP,0},{WM_LBUTTONDOWN,0},{WM_LBUTTONUP,0},{key,VK_ESCAPE}},gray)==0);
        auto ask=[&](vector<pair<UINT,WPARAM>> steps){
            script=move(steps);at=0;spot=0;motion::frames.request();
            return menu::ask(nullptr,L"Вопрос",L"Текст",{L"Да",L"Отмена"},0xe7e8,true);
        };
        assert(ask({{key,VK_RETURN}})==2&&ask({{key,VK_LEFT},{key,VK_RETURN}})==1&&ask({{key,VK_ESCAPE}})==0);
        menu::frame=nullptr;CloseHandle(stopEvent);stopEvent=nullptr;
        puts("PASS own menus and questions: keyboard, mouse, disabled rows and outside click");
    }
    soundWindow=layer(L"Test Volume");
    showVolume(.64f,false);pump(400);assert(IsWindowVisible(soundWindow)&&volume.value==.64f);
    showVolume(.25f,true);pump(250);assert(volume.mute&&volume.value==.25f);
    hideVolume();assert(!IsWindowVisible(soundWindow));soundLayer={};DestroyWindow(soundWindow);
    puts("PASS simulated session switch, player button and volume indication without changing sound");
        {
            // The language: asked first, kept with the settings, and not lost when they are written anew.
            setup::Window pick;assert(pick.asking&&pick.offered(setup::Window::Speech)&&!pick.offered(setup::Window::Early));
            Box b=pick.place(setup::Window::Speech+3);assert(pick.over(b.x+20,b.y+20)==setup::Window::Speech+3);
            pick.act(setup::Window::Speech+3);assert(language()==En&&pick.asking&&chosenLanguage(ini)<0);
            pick.event(WM_KEYDOWN,VK_LEFT,0);assert(language()==De);
            pick.act(setup::Window::Go);assert(!pick.asking&&!pick.done&&chosenLanguage(ini)==De&&!pick.offered(setup::Window::Speech));
            prefs.save();assert(chosenLanguage(ini)==De);
            {
                // An installed program is met with a question, a new one with the folder.
                using S=setup::Window;S again;again.present=true;again.fresh=true;again.act(S::Go);
                assert(again.picking&&again.offered(S::Fix)&&again.offered(S::Update)&&again.offered(S::Erase)&&again.offered(S::More)&&!again.offered(S::Early)&&!again.offered(S::Back));
                assert(again.pick==S::Update);again.event(WM_KEYDOWN,VK_UP,0);assert(again.pick==S::Fix);again.event(WM_KEYDOWN,VK_DOWN,0);assert(again.pick==S::Update);again.event(WM_KEYDOWN,VK_DOWN,0);assert(again.pick==S::Erase);
                again.event(WM_KEYDOWN,VK_DOWN,0);assert(again.pick==S::Erase);
                again.fresh=false;again.event(WM_KEYDOWN,VK_UP,0);assert(again.pick==S::Fix&&!again.offered(S::Update));
                again.act(S::More);assert(!again.picking&&again.offered(S::Early)&&again.offered(S::Back)&&!again.offered(S::Erase));
                again.act(S::Back);assert(again.picking&&!pick.picking&&!pick.offered(S::Back));
            }
            setup::Window first;first.only=true;first.act(setup::Window::Speech);first.act(setup::Window::Leave);assert(chosenLanguage(ini)==Uk);
            WritePrivateProfileStringW(L"Dock",L"Language",nullptr,ini.c_str());language()=Ru;prefs.save();assert(chosenLanguage(ini)<0);
            puts("PASS language: chosen by mouse and keyboard, kept and written again");
        }
        
    {
        // Copying, moving and reading an archive through Windows itself, inside the folder of the test.
        wstring dir=root+L"\\files",to=dir+L"\\to";CreateDirectoryW(dir.c_str(),nullptr);CreateDirectoryW(to.c_str(),nullptr);
        auto put=[&](const wstring& p,const string& text){auto f=_wfopen(p.c_str(),L"wb");fwrite(text.data(),1,text.size(),f);fclose(f);};
        put(dir+L"\\a.txt","text");put(dir+L"\\b.txt","more");
        assert((FileJob{FileJob::Copy,{dir+L"\\a.txt"},to}.run()&&exists(dir+L"\\a.txt")&&exists(to+L"\\a.txt")));
        assert((FileJob{FileJob::Move,{dir+L"\\b.txt"},to}.run()&&!exists(dir+L"\\b.txt")&&exists(to+L"\\b.txt")));
        assert((FileJob{FileJob::Copy,{to+L"\\b.txt"},to}.run()&&distance(filesystem::directory_iterator(to),{})==3)); // a copy beside the original
        assert((!FileJob{FileJob::Copy,{dir+L"\\absent"},to}.run()));
        // The smallest archive: one stored file in one folder.
        auto le=[](unsigned v,int n){string s;while(n--){s+=char(v&255);v>>=8;}return s;};
        string name="in/hi.txt",data="hello";unsigned crc=0x3610a686;
        string head=le(20,2)+le(0,2)+le(0,2)+le(0,2)+le(0x5c21,2)+le(crc,4)+le(5,4)+le(5,4)+le(unsigned(name.size()),2)+le(0,2);
        string local="PK\3\4"+head+name+data,central="PK\1\2"+le(20,2)+head+le(0,2)+le(0,2)+le(0,2)+le(0,4)+le(0,4)+name;
        put(dir+L"\\z.zip",local+central+string("PK\5\6")+le(0,4)+le(1,2)+le(1,2)+le(unsigned(central.size()),4)+le(unsigned(local.size()),4)+le(0,2));
        atomic<unsigned> now=0;auto top=Listing::read(dir+L"\\z.zip",now,0),in=Listing::read(dir+L"\\z.zip\\in",now,0);
        assert(!top.failed&&top.items.size()==1&&top.items[0].directory&&top.items[0].name==L"in");
        assert(!in.failed&&in.items.size()==1&&in.items[0].name==L"hi.txt"&&in.items[0].bytes==5);
        assert((FileJob{FileJob::Copy,{dir+L"\\z.zip\\in\\hi.txt"},to}.run()));wstring text;assert(readText(to+L"\\hi.txt",text)&&text==L"hello");
        filesystem::remove_all(dir);
        puts("PASS copy, move, a second copy, a missing file and reading out of an archive");
    }
    {
        RECT a{0,0,1920,1040};auto is=[&](Zone z,RECT r){auto q=zoneRect(z,a);return EqualRect(&q,&r)!=0;};
        assert(is(LeftHalf,{0,0,960,1040})&&is(BottomRight,{960,520,1920,1040})&&is(Whole,a)&&is(Middle,{320,104,1600,936}));
        auto go=[](initializer_list<int> keys){Zone z=NoZone;for(int k:keys)z=nextZone(z,k);return z;};
        assert(go({VK_LEFT,VK_DOWN,VK_DOWN})==NoZone&&go({VK_DOWN,VK_DOWN})==NoZone);
        assert(go({VK_LEFT,VK_UP})==TopLeft&&go({VK_LEFT,VK_UP,VK_RIGHT})==TopRight&&go({VK_RIGHT,VK_DOWN})==BottomRight&&go({VK_UP,VK_DOWN})==NoZone);
        assert(go({VK_UP})==Whole&&go({VK_LEFT,VK_DOWN,VK_UP})==LeftHalf&&go({VK_LEFT,VK_RIGHT})==RightHalf&&go({VK_DOWN})==BottomHalf&&go({VK_UP,VK_UP})==TopHalf);
        for(int n:{1,2,3,5,9,17,30}){
            vector<float> shapes;for(int i=0;i<n;i++)shapes.push_back(.5f+.35f*(i%6));
            Box room{50,64,1820,900};auto out=Deck::spread(shapes,room,34,38,560);
            for(int i=0;i<n;i++){
                auto b=out[i];assert(b.w>20&&abs(b.w/b.h-shapes[i])<.01f&&b.x>=room.x-1&&b.y>=room.y-1&&b.x+b.w<=room.x+room.w+1&&b.y+b.h+38<=room.y+room.h+1);
                for(int j=0;j<i;j++){auto q=out[j];assert(b.x>=q.x+q.w||q.x>=b.x+b.w||b.y>=q.y+q.h||q.y>=b.y+b.h);}
            }
        }
        Corners c;assert(c.look({0,0},1920,1080,false,0)<0&&c.look({0,0},1920,1080,false,100)<0&&c.look({1,1},1920,1080,false,150)==0&&c.look({0,0},1920,1080,false,900)<0);
        assert(c.look({500,0},1920,1080,false,950)<0&&c.look({1919,1079},1920,1080,false,1000)<0&&c.look({1919,1079},1920,1080,false,1200)==3);
        assert(c.look({500,500},1920,1080,false,1300)<0&&c.look({0,1079},1920,1080,true,1400)<0&&c.look({0,1079},1920,1080,false,1900)<0); // passing with a button held

        WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"TestProgram";RegisterClassW(&wc);
        auto make=[&](const wchar_t* title,DWORD style,int x){return CreateWindowExW(0,L"TestProgram",title,style|WS_VISIBLE,x,120,500,400,nullptr,nullptr,wc.hInstance,nullptr);};
        HWND one=make(L"Один",WS_OVERLAPPEDWINDOW,100),two=make(L"Два",WS_OVERLAPPEDWINDOW,300),fixed=make(L"Игра",WS_POPUP,500);
        auto list=openWindows();auto in=[&](HWND w){return find(list.begin(),list.end(),w)!=list.end();};
        assert(in(one)&&in(two)&&!in(island));
        RECT before{},now{};GetWindowRect(one,&before);
        assert(places.put(one,LeftHalf));pump(60);GetWindowRect(one,&now);assert(!EqualRect(&before,&now)&&places.zoneOf(one)==LeftHalf);
        assert(places.put(one,TopLeft)&&places.put(one,NoZone));pump(60);GetWindowRect(one,&now);assert(EqualRect(&before,&now)&&places.zoneOf(one)==NoZone);
        assert(!places.put(fixed,LeftHalf)&&!places.put(nullptr,LeftHalf)); // a game keeps its size
        assert(places.lift(one,true));pump(60);assert(Places::onTop(one));places.release();pump(60);assert(!Places::onTop(one)&&places.lifted.empty());
        assert(Places::keep({one,two,fixed})==2);
        SetWindowPos(one,nullptr,20,20,300,300,SWP_NOZORDER);ShowWindow(two,SW_MINIMIZE);
        assert(Places::back({one,two,fixed})==2);pump(80);GetWindowRect(one,&now);assert(EqualRect(&before,&now)&&!IsIconic(two));
        if(auto f=_wfopen(Places::path().c_str(),L"wt, ccs=UTF-8")){fputws(L"мусор\n0\t90000\t0\t90900\t900\tTestProgram\tC:\\x.exe\n0\t1\t1\n",f);fclose(f);}
        assert(Places::back({one,two})==0);
        shade.follow(one,1920,1080,false);assert(IsWindowVisible(shade.w)&&above(one,shade.w)&&!above(shade.w,one));
        shade.follow(nullptr,1920,1080,false);assert(!IsWindowVisible(shade.w));
        ShowWindow(two,SW_MINIMIZE);
        HWND chosen=nullptr;deck.choose=[&](HWND w){chosen=w;};
        assert(deck.show({one,two,fixed},false,1,1920,1080,true)&&deck.tiles.size()==3&&deck.tiles[1].folded);pump(320);
        deck.image->save(L"build\\deck.png");
        SendMessageW(deck.w,WM_KEYDOWN,VK_RIGHT,0);assert(deck.chosen==1);SendMessageW(deck.w,WM_KEYDOWN,VK_LEFT,0);SendMessageW(deck.w,WM_KEYDOWN,VK_LEFT,0);assert(deck.chosen==2);
        SendMessageW(deck.w,WM_KEYDOWN,VK_RETURN,0);assert(chosen==fixed&&!deck.open&&deck.pictures.empty());
        chosen=nullptr;assert(deck.show({one,two},true,1,1920,1080,false));deck.step(1);deck.image->save(L"build\\deck-strip.png");
        auto b=deck.tiles[0].box;SendMessageW(deck.w,WM_LBUTTONUP,0,MAKELPARAM(int(b.x+9),int(b.y+9)));assert(chosen==one&&!IsWindowVisible(deck.w));
        assert(!deck.show({},true,1,1920,1080,false)&&deck.show({},false,1,1920,1080,false));SendMessageW(deck.w,WM_KEYDOWN,VK_ESCAPE,0);assert(!deck.open);
        for(HWND w:{one,two,fixed,deck.w,shade.w})DestroyWindow(w);
        shade={};deck.w=nullptr;DeleteFileW(Places::path().c_str());
        puts("PASS halves and quarters, all windows, switcher, corners, on top, dimming and remembered places");
    }
    ready=false;motion::frames.stop();islandLayer={};quickLayer={};barLayer={};
    for(int i=0;i<3;i++){cards[i]={};DestroyWindow(widgets[i]);}
    DestroyWindow(island);DestroyWindow(popup);DestroyWindow(bar);
    stopGraphics();CoUninitialize();
}
int main(int argc,char**){
    setvbuf(stdout,nullptr,_IONBF,0); // a failed check must not swallow what was said before it
    if(argc>1){
        SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        int n=0;auto v=CommandLineToArgvW(GetCommandLineW(),&n);return n>3?extra(v):game();
    }
    SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    auto original=GetThreadDesktop(GetCurrentThreadId());
    auto name=L"MacDesktop-Tests-"+to_wstring(GetCurrentProcessId());
    HDESK isolated=CreateDesktopW(name.c_str(),nullptr,nullptr,0,
        DESKTOP_CREATEWINDOW|DESKTOP_CREATEMENU|DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS,nullptr);
    if(!isolated||!SetThreadDesktop(isolated)){printf("No isolated desktop %lu\n",GetLastError());return 2;}
    run();raisedDesktop(name);
    motion::frames.init();otherMonitor(name);motion::frames.stop();
    SetThreadDesktop(original);CloseDesktop(isolated);
}
