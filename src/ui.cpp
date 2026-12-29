#include "common.h"
#include "shell.h"
#include "canvas.h"
#include "desktop.h"
#include "samples.h"
#include "notes-window.h"
#include "calc.h"
#include "wallpaper.h"
#include <propkey.h>
#include <powrprof.h>
#include <mmsystem.h>
#include "effects.h"
#include "deck.h"
#include "shoot.h"
#include "record.h"
#include "chime.h"
#include "live.h"
#include "copies.h"
#include "hello.h"
#include "player.h"

int exportPreviews(){return samples();}
int setupWindow(bool only){static setup::Window w;w.only=only;return w.run();}

namespace {
HWND menuOwner,dock,settings,bar,widgets[WidgetKinds],clockWindow,tip;
UINT shellRestart;
NOTIFYICONDATAW tray{sizeof(tray)};
int sw,sh,usableBottom;
float scale=1,panelScale=1,widgetScale=1;
float roomScale=1; // the size of the widgets before they had to share the room
bool full=false,showingClock=false,ready=false;
bool deskChosen=true; // the desktop itself is in use, even with windows beside it
bool deskFront=true,startOpen=false,menuOpen=false; // what is in front of the user now
bool swapped=false; // Start was really open and we have closed it
double barUntil=0,swapUntil=0,nativeUntil=0,launcherClosed=0;
bool swapToggle=false; // Win was pressed while our menu was open: only close it
HWND previousActive=nullptr;
array<vector<HWND>,mostIcons> itemWindows; // the front one first
int dragIndex=-1;
bool didDrag=false;
unique_ptr<Canvas> workImage;
bool workAnimating=false,workDirty=true;
wstring username;
float coordX(LPARAM b){return GET_X_LPARAM(b);}
float coordY(LPARAM b){return GET_Y_LPARAM(b);}
void hoverWatch(HWND window){
    TRACKMOUSEEVENT event{sizeof(event),TME_LEAVE,window,0};
    TrackMouseEvent(&event);
}
bool reopen=false; // the language has changed: the guard starts the interface anew
void redraw(){workDirty=true;InvalidateRect(settings,nullptr,FALSE);}
void sound(chime::Kind k){if(prefs.on[UiSounds]&&!full)chime::play(k);}
void notify(){
    if(screen::second)return; // one icon is enough
    tray.hWnd=dock;tray.uID=1;tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;tray.uCallbackMessage=WM_APP+1;
    tray.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(10));
    if(!tray.hIcon)tray.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    wcscpy(tray.szTip,ru(L"MacDesktop • Настройки"));Shell_NotifyIconW(NIM_ADD,&tray);
}
shared_ptr<Shot> dockShot,barShot,quickShot; // what lies under the glass
motion::Layer dockLayer,barLayer,cards[WidgetKinds],clockLayer,tipLayer;
motion::Slide transition;
motion::Fold fold;
HWND popup=nullptr,island=nullptr,soundWindow=nullptr;
motion::Layer soundLayer;
AudioDevice audioDevice;
bool volumeMoving=false;
void drawQuick();
motion::Layer islandLayer;
motion::Layer quickLayer;
float popupScale=1;
bool quickMoving=false;
HWND startPanel=nullptr;
motion::Layer launcherLayer;
HWND powerWindow=nullptr;
motion::Layer powerLayer;
HWND arrangeWindow=nullptr;
motion::Layer arrangeLayer;
HWND playerWindow=nullptr; // the music on the whole screen
motion::Layer playerLayer;
void drawPlayer();
void showPlayer();
void hidePlayer(bool immediate=false);
HWND glanceWindow=nullptr; // the large look at a file
motion::Layer glanceLayer;
float glanceScale=1;
bool glanceExplorer=false; // follows the choice in Explorer, not in our own window
bool arranging=false; // the widgets are being moved on the dimmed desktop
double launcherShown=0,tapped=-10000;
bool tapOpened=false;
bool locked=false;   // Windows shows its own lock screen
bool greeting=false; // "hello" covers the desktop
bool askLater=false; // ask for the city once nothing covers the desktop
int nextMenu=-1;     // the pointer moved to another title while a menu was open
float startScale=1;
// Over a full-screen program the bar comes only together with the Win menu and with what is opened from the bar.
bool barOverFull(){return launcherLayer.wanted||quickLayer.wanted||startOpen||(menuOpen&&barLayer.wanted);}
void closeQuick(bool immediate=false);
void closeLauncher(bool immediate=false);
motion::Tween opening;
bool dockMoving=false,barMoving=false,openingWindow=false;

double holdDock=0,hideAfter=0;
// The light on the rim of a glass window follows the pointer, a little behind it.
struct Glint {
    motion::Spring x,y,power;
    float toX=0,toY=0,to=0;
    double last=0;
    bool moving=false;
    void look(motion::Layer& l,float unit){
        if(!l.wanted||!l.image){
            if(l.image)l.image->light={};
            power.snap();to=0;moving=false;return;
        }
        auto& c=*l.image;const Box b=c.plate;POINT p{};
        const bool here=prefs.glass&&prefs.on[GlassLight]&&motion::options.desktop&&b.w>0&&screen::pointer(&p);
        const float px=p.x-l.x,py=p.y-l.y,inside=min({px-b.x,b.x+b.w-px,py-b.y,b.y+b.h-py});
        // Far from the edge, inside or outside, there is nothing to light.
        const float away=inside>0?inside:hypotf(max({b.x-px,0.f,px-b.x-b.w}),max({b.y-py,0.f,py-b.y-b.h}));
        const float want=here&&away<170*unit;
        if(want==to&&(!want||(abs(px-toX)<.5f&&abs(py-toY)<.5f)))return;
        if(want){toX=px;toY=py;if(power.value<.01f){x.snap(px);y.snap(py);}}
        to=want;c.light.unit=unit;
        if(!moving){moving=true;last=motion::now()-8;}
        motion::frames.request();
    }
    // True when the window has to be drawn again.
    bool step(double t,Canvas& c){
        if(!moving)return false;
        const float dt=clamp(float(t-last)/1000,0.f,.04f);last=t;
        auto go=[dt](motion::Spring& s,float goal,float decay,float speed,float close){
            const bool more=s.step(goal,dt,decay,speed)&&(abs(s.value-goal)>close||abs(s.velocity)>close*30);if(!more)s.snap(goal);return more;
        };
        const bool a=go(x,toX,30,14,.4f),b=go(y,toY,30,14,.4f),d=go(power,to,16,8,.01f);
        moving=a||b||d;c.light.x=x.value;c.light.y=y.value;c.light.power=motion::unit(power.value);
        if(moving)motion::frames.request();
        return true;
    }
} glints[3];
void followLight(){glints[0].look(dockLayer,scale);glints[1].look(quickLayer,popupScale);glints[2].look(launcherLayer,startScale);}
void moveDock(){
    if(!dockMoving)layout.last=motion::now();
    dockMoving=true;motion::frames.request();
}
void hideTip(bool immediate=false){
    KillTimer(dock,2);
    if(immediate)tipLayer.cancel();
    else{tipLayer.aim(false,motion::options.dock?115:0);tipLayer.present(motion::now());}
}
void closePeek(){KillTimer(dock,13);peek.hide();}
void showPeek(int j){
    auto b=layout.hits[j];
    POINT p{lround(layout.x+b.x+b.w/2),lround(layout.y+b.y-4*scale)};
    if(prefs.side)p={lround(prefs.side==1?layout.x+b.x-8*scale:layout.x+b.x+b.w+8*scale),lround(layout.y+b.y+b.h/2)};
    peek.open=[](HWND w){if(IsIconic(w))ShowWindowAsync(w,SW_RESTORE);SetForegroundWindow(w);};
    if(peek.show(order[j],itemWindows[order[j]],p,prefs.side,scale,sw,sh))SetTimer(dock,13,60,nullptr);
}
void showTip(){
    int j=layout.hover;
    if(j<0||order[j]<0||full||showingClock||!dockLayer.wanted||dragIndex>=0||peek.item==order[j]){hideTip();return;}
    wstring title=itemName(order[j]);
    auto b=layout.hits[j];
    int w=int((34+title.length()*8.8)*scale),h=int(38*scale);
    int x=layout.x+b.x+b.w/2-w/2,y=layout.y+b.y-h-5;
    if(prefs.side){
        x=prefs.side==1?layout.x+b.x-w-12:layout.x+b.x+b.w+12;
        y=layout.y+b.y+b.h/2-h/2;
    }
    tipLayer.set(tip,clamp(x,0,sw-w),clamp(y,0,sh-h),w,h);tipLayer.dy=8*scale;
    auto& c=*tipLayer.image;c.begin();
    c.grad({0,0,float(w),float(h)},h*.5f,0x3a3b49,0x1c1d27,.96f,.95f);c.box({.5f,.5f,w-1.f,h-1.f},h*.5f-.5f,white,.24f,1);
    c.text(title,{1,0,float(w-2),float(h)},14*scale,white,550,1);
    if(c.end()){
        tipLayer.aim(true,motion::options.dock?155:0);
        tipLayer.present(motion::now());
    }
}
// Keeps the picture for the canvas and forgets the old plates when it is another one.
void lay(Canvas& c,const shared_ptr<Shot>& shot,int x,int y){
    if(c.behind!=shot||c.originX!=x||c.originY!=y){c.behind=shot;c.originX=x;c.originY=y;c.dropPanes();}
}
void paintDock(double t=motion::now()){
    if(!dockLayer.image||showingClock||full)return;
    auto& image=*dockLayer.image;lay(image,prefs.glass?dockShot:nullptr,layout.x,layout.y);
    image.begin();layout.draw(image,t);
    if(image.end()){dockLayer.dirty=true;dockLayer.present(t);}
    if(tipLayer.wanted)showTip();
}
void hideVolume(){
    if(GetCapture()==soundWindow&&soundWindow)ReleaseCapture();
    soundLayer.cancel();volume.until=0;
}
void paintVolume(double t){
    if(!soundLayer.wanted||!soundLayer.image){soundLayer.present(t);return;}
    auto& c=*soundLayer.image;c.begin();
    {Transform tr(c,at(0,0,scale));volume.draw(c,t);}
    if(c.end()){soundLayer.dirty=true;soundLayer.present(t);}
    if(volume.level.active(t))motion::frames.request();
}
void showVolume(float v,bool mute){
    double now=motion::now();
    capsule.loud=v;capsule.mute=mute;
    if(playerLayer.wanted){drawPlayer();return;}
    if(capsule.open&&capsule.player){capsule.changed=true;motion::frames.request();return;} // the capsule shows it itself
    if(quickLayer.wanted&&!quick.search){
        quick.level=v;quick.muted=mute;drawQuick();return;
    }
    if(!soundWindow||!prefs.panel||full||showingClock)return;
    float center=sw/scale-barMargin(sw/scale)-297;
    for(auto& [b,id]:barAreas)if(id==9)center=b.x+b.w*.5f;
    int w=ceil(VolumeDisplay::width*scale);
    soundLayer.set(soundWindow,clamp(int(round(center*scale-w*.5f)),0,sw-w),round((barHeight()-6)*scale),
                   w,ceil(VolumeDisplay::height*scale));
    if(!IsWindowVisible(soundWindow))backdrop(*soundLayer.image,soundLayer.x,soundLayer.y);
    soundLayer.dy=-16*scale;
    volume.set(v,mute,now,soundLayer.wanted);volumeMoving=volume.level.active(now);
    soundLayer.aim(true,motion::options.desktop?195:0);
    paintVolume(now);
    SetTimer(dock,6,1850,nullptr);
}
void speaker(){
    if(soundLayer.wanted){hideVolume();return;}
    audioDevice.attach(dock,motion::now(),true);
    auto device=audioDevice.endpoint;
    float level=0;BOOL muted=FALSE;
    if(!device||FAILED(device->GetMasterVolumeLevelScalar(&level))||FAILED(device->GetMute(&muted))){
        openPath(L"ms-settings:sound");return;
    }
    showVolume(level,muted);
}
LRESULT soundProc(HWND w,UINT msg,WPARAM key,LPARAM l){
    if(msg==WM_RBUTTONUP){hideVolume();openPath(L"ms-settings:sound");return 0;}
    if(!soundLayer.wanted||!audioDevice.endpoint)return DefWindowProcW(w,msg,key,l);
    auto device=audioDevice.endpoint;
    float x=coordX(l)/scale,y=coordY(l)/scale;
    if(msg==WM_LBUTTONUP&&GetCapture()==w){ReleaseCapture();return 0;}
    if(msg==WM_LBUTTONDOWN){
        int hit=volume.hit(x,y);
        if(hit==1){
            if(SUCCEEDED(device->SetMute(!volume.mute,nullptr)))showVolume(volume.value,!volume.mute);
            return 0;
        }
        if(hit!=2)return 0;
        SetCapture(w);
    }
    if((msg==WM_MOUSEMOVE||msg==WM_LBUTTONDOWN)&&GetCapture()==w){
        float v=clamp((x-76)/239.f,0.f,1.f);
        if(SUCCEEDED(device->SetMasterVolumeLevelScalar(v,nullptr)))showVolume(v,volume.mute);
        return 0;
    }
    return DefWindowProcW(w,msg,key,l);
}
constexpr int leaveDelay=20; // ms between the pointer leaving a panel and the panel closing
int pollRate=48;
void paintCapsule(double now){
    auto& cap=capsule;
    cap.poll(now);
#ifndef LOCAL_TEST
    if(exchange(cap.rang,false)&&prefs.on[TimerSound]){
        wchar_t folder[MAX_PATH]{};GetWindowsDirectoryW(folder,MAX_PATH);
        if(!PlaySoundW((wstring(folder)+L"\\Media\\Alarm01.wav").c_str(),nullptr,SND_FILENAME|SND_ASYNC|SND_NODEFAULT))
            PlaySoundW(L"SystemExclamation",nullptr,SND_ALIAS|SND_ASYNC);
    }
#endif
    if(cap.song.active()&&cap.song.playing&&((cap.player&&cap.open)||cap.nowPlaying())&&now-cap.beat>=30){
        cap.changed=true;cap.beat=now;
        if(float peak=audioDevice.peak();peak>=0)cap.hear(peak);
    }
    bool lapsShown=cap.open&&!cap.player&&cap.laps&&cap.lap.on;
    if(lapsShown&&now-cap.beat>=60){cap.changed=true;cap.beat=now;}
    // Without the bar only an open panel or something worth telling stays on screen,
    // unless the user wants the capsule on its own.
    bool blocked=showingClock||playerLayer.wanted||(full&&!prefs.islandFull);
    bool alone=cap.open||full||prefs.solo||(prefs.panel&&(!cap.notice.empty()||cap.timer.finished));
    if(blocked||(!barLayer.wanted&&!alone)||!cap.visible()){
        if(blocked){cap.unfold(false);cap.snap();cap.over=false;}
        if(island&&GetCapture()==island)ReleaseCapture();
        if(islandLayer.wanted||islandLayer.dirty){
            islandLayer.aim(false,!blocked&&motion::options.desktop?110:0);
            islandLayer.present(now);
        }
        cap.changed=true;return;
    }
    float k=scale;
    int width=ceil(Capsule::width*k),height=ceil(Capsule::height*k);
    if(!cap.changed&&islandLayer.wanted&&islandLayer.image&&islandLayer.image->width==width){
        islandLayer.present(now);if(lapsShown)motion::frames.request();return;
    }
    if(!islandLayer.wanted){cap.prev=0;cap.span.snap(cap.target());}
    cap.changed=cap.advance(now);
    islandLayer.set(island,(sw-width)/2,0,width,height);
    auto& c=*islandLayer.image;c.begin();
    {Transform tr(c,at(0,0,k));cap.draw(c);}
    if(c.end()){
        islandLayer.dy=-16*k;
        islandLayer.aim(true,motion::options.desktop?235:0);
        islandLayer.present(now);
    }
    if(cap.changed||lapsShown)motion::frames.request();
}
void readLoud(){
    BOOL muted=FALSE;if(audioDevice.endpoint)audioDevice.endpoint->GetMute(&muted);
    capsule.loud=endpointLevel();capsule.mute=muted;
}
void setLoud(float v){
    if(v<0)return;
    if(capsule.mute&&audioDevice.endpoint)audioDevice.endpoint->SetMute(FALSE,nullptr);
    capsule.loud=endpointLevel(clamp(v,0.f,1.f));capsule.mute=false;capsule.changed=true;motion::frames.request();
}
void switchMute(){if(audioDevice.endpoint&&SUCCEEDED(audioDevice.endpoint->SetMute(!capsule.mute,nullptr)))capsule.mute=!capsule.mute;}
// One click of the wheel is two hundredths.
void turnLoud(WPARAM wheel){if(const float v=endpointLevel();v>=0)setLoud(v+GET_WHEEL_DELTA_WPARAM(wheel)/6000.f);}
void openTimer(bool player=false,bool focus=true){
    hideVolume();closeQuick(true);readLoud();capsule.player=player;capsule.unfold(true);paintCapsule(motion::now());
    // A click on the pill must not take the focus away from the program in use.
    if(focus){SetForegroundWindow(island);SetFocus(island);}
}
void showSpace(Page p);
LRESULT islandProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    auto& cap=capsule;
    if(msg==WM_CLOSE||msg==WM_CANCELMODE||(msg==WM_KEYDOWN&&a==VK_ESCAPE)||
       (msg==WM_ACTIVATE&&LOWORD(a)==WA_INACTIVE)){
        cap.unfold(false);cap.over=false;cap.hot=cap.pressed=-1;cap.changed=true;
        if(GetCapture()==w)ReleaseCapture();
    }else if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
        if(cap.pressed==Capsule::Loud&&GetCapture()==w&&msg==WM_MOUSEMOVE){
            if(const float v=cap.loudAt(coordX(b)/scale);abs(v-cap.loud)>=.004f)setLoud(v);
            return 0;
        }
        if(msg==WM_MOUSEMOVE){hoverWatch(w);KillTimer(dock,9);}
        else if(cap.open)SetTimer(dock,9,leaveDelay,nullptr);
        int id=msg==WM_MOUSELEAVE?-1:cap.hit(coordX(b)/scale,coordY(b)/scale);
        if(cap.open||id!=0)KillTimer(dock,11);
        else if(cap.hot!=0)SetTimer(dock,11,50,nullptr);
        if(cap.over==(id==0)&&cap.hot==id)return 0;
        cap.over=id==0;cap.hot=id;cap.changed=true;
    }else if(msg==WM_LBUTTONDOWN&&islandLayer.wanted){
        cap.pressed=cap.hit(coordX(b)/scale,coordY(b)/scale);
        if(cap.pressed>=0)SetCapture(w);
        if(cap.pressed==Capsule::Loud)setLoud(cap.loudAt(coordX(b)/scale));
        return 0;
    }else if(msg==WM_MOUSEWHEEL&&islandLayer.wanted){
        turnLoud(a);return 0;
    }else if(msg==WM_CAPTURECHANGED){
        cap.pressed=-1;return 0;
    }else if(msg==WM_LBUTTONUP){
        int pressed=exchange(cap.pressed,-1);
        if(GetCapture()==w)ReleaseCapture();
        int id=cap.hit(coordX(b)/scale,coordY(b)/scale);
        if(!islandLayer.wanted||id<0||id!=pressed)return 0;
        if(!cap.open&&id==0){openTimer(!cap.timer.finished,false);return 0;}
        if(id==Capsule::Side){if(cap.circle()==Capsule::MusicCircle)openTimer(true,false);else showSpace(WeatherPage);return 0;}
        if(id>=201&&id<=203){transport::request(id,cap.song);return 0;}
        if(id==Capsule::Loud)return 0;
        if(id==Capsule::Mute){switchMute();cap.changed=true;motion::frames.request();return 0;}
        if(id==Capsule::ShowFull){showPlayer();return 0;}
        if(id>=0)cap.action(id,motion::now());
    }else return DefWindowProcW(w,msg,a,b);
    motion::frames.request();return 0;
}
// The clear bar looks at the picture as well, to choose the colour of its letters.
bool looksUnder(){return prefs.glass||prefs.bar==2;}
void paintBar(){
    if(!prefs.panel){barAreas.clear();capsule.measure(sw/scale);}
    if(!prefs.panel||(full&&!barOverFull())||showingClock)return;
    barLayer.set(bar,0,0,sw,ceil(barHeight()*scale));
    barLayer.dy=-barHeight()*scale;
    auto& c=*barLayer.image;lay(c,looksUnder()?barShot:nullptr,0,0);c.begin();
    {Transform tr(c,at(0,0,scale));topBar(c,sw/scale);}
    if(c.end()){
        barLayer.present(motion::now());capsule.measure(sw/scale);
        motion::frames.request();
    }
}
struct WidgetDrag {
    int index=-1;
    bool moved=false;
    POINT start{};
    int x=0,y=0;
    void reset(){index=-1;moved=false;}
} widgetDrag;
// The room for a widget. Those of a stack all take the room of the largest one, so that nothing jumps when they turn over.
static float roomOf(int i,bool high,float card=180,float wide=378){
    auto one=[&](int j){return (!high&&widgetWide[j]?wide:card)*widgetGrow(j);};
    if(!inStack(i))return one(i);
    float all=0;for(int j=0;j<WidgetKinds;j++)if(inStack(j))all=max(all,one(j));
    return all;
}
static int& placeX(int i){return inStack(i)?prefs.stackX:prefs.widgetX[i];}
static int& placeY(int i){return inStack(i)?prefs.stackY:prefs.widgetY[i];}
static int travelX(int i){return max(1,sw-int(ceil(roomOf(i,false,204,402)*widgetScale)));}
static int minY(){return prefs.panel?lround(barHeight()*scale):0;}
static int travelY(int i){return max(1,usableBottom-minY()-int(ceil(roomOf(i,true,204)*widgetScale)));}
// The cells of the widgets nobody has moved, in units from the corner. The first three keep
// their places, the others fill the free room above the dock.
static Point freeCell(int i){
    auto w=[](int j){return roomOf(j,false);};
    auto h=[](int j){return roomOf(j,true);};
    if(inStack(i))i=stackStep(-1,1); // the stack stands where its first widget would
    vector<Box> taken{{0,0,w(0),h(0)},{w(0)+18,0,w(1),h(1)},{0,max(h(0),h(1))+18,w(2),h(2)}};
    if(i<3)return {taken[i].x,taken[i].y};
    const float s=widgetScale,right=sw/s-36*scale/s,low=(usableBottom-minY())/s-(prefs.side?40:130)*scale/s;
    for(int j=3;j<=i;j++){
        if(j!=i&&!(inStack(j)?j==stackStep(-1,1):widgetShown(j)))continue;
        Box spot{0,0,w(j),h(j)};bool found=false;
        for(int block=0;block<12&&!found;block++)for(int row=0;row<12&&!found;row++)for(int k=0;k<2&&!found;k++){
            spot.x=(block*2+k)*198;spot.y=row*198;
            found=spot.x+spot.w<=right&&spot.y+spot.h<=low&&none_of(taken.begin(),taken.end(),[&](auto& b){
                return spot.x<b.x+b.w+17&&b.x<spot.x+spot.w+17&&spot.y<b.y+b.h+17&&b.y<spot.y+spot.h+17;});
        }
        if(!found){spot.x=max(0.f,right-spot.w-j*22);spot.y=max(0.f,low-spot.h);} // no room is left: in a row at the end
        if(j==i)return {spot.x,spot.y};
        taken.push_back(spot);
    }
    return {0,0};
}
// Where a widget stands by the saved settings, or by default.
static POINT savedSpot(int i,bool standard=false){
    float s=widgetScale,pad=12*widgetGrow(i);
    int left=round((prefs.side==2?90:18)*scale),top=round((prefs.panel?barHeight()+19:20)*scale);
    const int savedX=placeX(i),savedY=placeY(i);bool moved=!standard&&savedX>=0&&savedY>=0;
    Point cell=moved?Point{0,0}:freeCell(i);
    return {!standard&&savedX>=0?MulDiv(savedX,travelX(i),10000):
            clamp(int(left+round((cell.x-pad)*s)),0,travelX(i)),
        !standard&&savedY>=0?minY()+MulDiv(savedY,travelY(i),10000):
            clamp(int(top+round((cell.y-pad)*s)),minY(),minY()+travelY(i))};
}
static Box cardBox(int i,int x,int y){float g=widgetScale*widgetGrow(i);return {x+12*g,y+12*g,(widgetWide[i]?378:180)*g,180*g};}
// Moves a card to the nearest place where it lies on nothing. False: there is none.
static bool freeSpot(int i,POINT& p,const vector<Box>& taken){
    auto covered=[&](int x,int y){auto a=cardBox(i,x,y);return any_of(taken.begin(),taken.end(),[&](auto& b){
        return a.x+a.w>b.x+1&&b.x+b.w>a.x+1&&a.y+a.h>b.y+1&&b.y+b.h>a.y+1;});};
    if(!covered(p.x,p.y))return true;
    const int step=max(4,int(9*widgetScale)),low=minY(),w=(widgetWide[i]?402:204)*widgetScale*widgetGrow(i),h=204*widgetScale*widgetGrow(i);
    const POINT from=p;double best=1e18;
    for(int y=low;y<=max(low,usableBottom-h);y+=step)for(int x=0;x<=max(0,sw-w);x+=step){
        double away=hypot(x-from.x,y-from.y);if(away<best&&!covered(x,y)){best=away;p={x,y};}
    }
    return best<1e18;
}
// A further monitor may be smaller or of another shape: there the cards step aside for each other and for the dock,
// and become smaller when the room does not suffice.
static POINT fitted[WidgetKinds];
static void fitWidgets(){
    if(!screen::second)return;
    static vector<int> known;vector<int> now{sw,sh,usableBottom,minY(),prefs.side,int(prefs.autoHide),layout.x,layout.y,int(layout.base.w),int(layout.base.h),int(scale*1000),int(roomScale*1000),prefs.stackX,prefs.stackY};
    for(int i=0;i<WidgetKinds;i++)now.insert(now.end(),{int(widgetShown(i)),prefs.widgetSize[i],prefs.widgetX[i],prefs.widgetY[i]});
    if(now==known)return;
    known=now;
    for(float k=roomScale;;k*=.92f){
        widgetScale=k;vector<Box> taken;bool ok=true;
        if(!prefs.autoHide)taken.push_back({layout.x+layout.base.x,layout.y+layout.base.y,layout.base.w,layout.base.h});
        for(int i=0;i<WidgetKinds;i++){
            fitted[i]=savedSpot(i);if(!widgetShown(i))continue;
            ok=freeSpot(i,fitted[i],taken)&&ok;taken.push_back(cardBox(i,fitted[i].x,fitted[i].y));
        }
        if(ok||k<roomScale*.5f)return;
    }
}
static POINT widgetSpot(int i,bool standard=false){
    if(!screen::second||standard)return savedSpot(i,standard);
    fitWidgets();return fitted[i];
}
void fillPlan(bool standard=false){
    fitWidgets();
    plan.sw=sw;plan.sh=sh;plan.top=minY();plan.bottom=usableBottom;plan.k=widgetScale;plan.held=-1;
    bool same=true;
    for(int i=0;i<WidgetKinds;i++){
        auto p=widgetSpot(i,standard),saved=widgetSpot(i);
        plan.x[i]=p.x;plan.y[i]=p.y;same=same&&p.x==saved.x&&p.y==saved.y;
    }
    plan.changed=!same;
}
void savePlan(){
    for(int i=0;i<WidgetKinds;i++){
        if(!widgetShown(i)&&inStack(i))continue; // the one on show speaks for the stack
        // An untouched widget keeps following the standard place.
        auto saved=widgetSpot(i),normal=widgetSpot(i,true);
        if(plan.x[i]==normal.x&&plan.y[i]==normal.y)placeX(i)=placeY(i)=-1;
        else if(plan.x[i]!=saved.x||plan.y[i]!=saved.y){
            placeX(i)=min(10000,MulDiv(plan.x[i],10000,travelX(i)));
            placeY(i)=min(10000,MulDiv(plan.y[i]-minY(),10000,travelY(i)));
        }
    }
    prefs.save();plan.changed=false;
}
void paintWidgets(bool pictureChange=false,bool rearrange=false);
void finishDragging(HWND w){
    if(widgetDrag.index<0)return;
    int i=widgetDrag.index;
    if(widgetDrag.moved&&!arranging){
        placeX(i)=min(10000,MulDiv(cards[i].x,10000,travelX(i)));
        placeY(i)=min(10000,MulDiv(cards[i].y-minY(),10000,travelY(i)));
        prefs.save();
    }
    const bool settle=widgetDrag.moved&&!arranging&&screen::second;
    widgetDrag.reset();
    if(GetCapture()==w)ReleaseCapture();
    if(settle)paintWidgets(false,true);
}
void dragWidget(HWND w,int i,UINT msg,LPARAM coords){
    auto& layer=cards[i];
    POINT point{GET_X_LPARAM(coords),GET_Y_LPARAM(coords)};
    if(!ClientToScreen(w,&point)&&!GetCursorPos(&point))return;
    if(msg==WM_LBUTTONDOWN){
        if(!arranging){fillPlan();redraw();}
        widgetDrag.index=i;widgetDrag.moved=false;
        widgetDrag.start=point;
        double t=motion::now();
        widgetDrag.x=layer.x+lround(layer.travelX.value(t));
        widgetDrag.y=layer.y+lround(layer.travelY.value(t));
        SetCapture(w);
    }else if(msg==WM_MOUSEMOVE&&widgetDrag.index==i&&GetCapture()==w){
        int dx=point.x-widgetDrag.start.x,dy=point.y-widgetDrag.start.y;
        if(!widgetDrag.moved&&abs(dx)+abs(dy)<6*scale)return;
        if(!widgetDrag.moved)layer.stopMove(motion::now());
        widgetDrag.moved=true;layer.raise.snap(0);
        plan.move(i,widgetDrag.x+dx,widgetDrag.y+dy);
        layer.x=plan.x[i];layer.y=plan.y[i];
        layer.dirty=true;layer.present(motion::now());
        SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));
    }
}
HWND layer(const wchar_t* name,bool top=true,bool passive=true,bool primary=false,HWND owner=nullptr);
void paintCard(int i,bool pictureChange=false,bool rearrange=false){
    if(!prefs.widgets||full||showingClock||widgetDrag.index==i||!widgetShown(i))return;
    // The window of a widget exists from the moment the widget is first switched on.
    if(!widgets[i]&&!(widgets[i]=layer((L"MacDesktop "+wstring(widgetNames[i])).c_str(),false)))return;
    fitWidgets();float s=widgetScale*widgetGrow(i);
    auto& layer=cards[i];
    auto spot=arranging?POINT{plan.x[i],plan.y[i]}:widgetSpot(i);
    int x=spot.x,y=spot.y;
    if(rearrange)layer.moveTo(x,y,motion::now(),35*min(i,5));
    layer.set(widgets[i],x,y,
              ceil((widgetWide[i]?402:204)*s),ceil(204*s),pictureChange);
    layer.dy=34*s;layer.dx=-8*s;
    auto& c=*layer.image;c.begin();
    {
        Transform tr(c,at(12*s,12*s,s));widget(c,i);
        if(inStack(i)){
            int n=0,at=0;for(int j=0;j<WidgetKinds;j++)if(inStack(j)){if(j==i)at=n;n++;}
            const float x=(widgetWide[i]?378:180)-9;
            if(n>1){c.box({x-5,90-n*5.f-2,10,n*10.f+4},5,0x141522,.38f);for(int j=0;j<n;j++)c.dot(x,95-n*5.f+j*10,j==at?3:2,white,j==at?1:.55f);}
        }
        if(arranging)c.box({-4,-4,widgetWide[i]?386.f:188.f,188},32,accentColor(),1,2.5f);
    }
    if(c.end())layer.present(motion::now());
    drop(c.lake);
}
void paintWidgets(bool pictureChange,bool rearrange){
    for(int i=0;i<WidgetKinds;i++)if(!pictureChange||i==ArtW)paintCard(i,pictureChange,rearrange);
}
// Behind the windows the widgets turn pale. Under the pointer and on the desktop they are bright again.
void calmCards(){
    const bool behind=prefs.on[QuietCards]&&!deskChosen&&!arranging&&!(settings&&previousActive==settings);
    for(auto& card:cards)card.calm(behind&&!card.raise.to,motion::options.desktop?220:0);
}
// The next widget of the stack comes to the same place.
void turnStack(int dir){
    static double last=-1000;const double t=motion::now();const int now=stackTop(),next=now<0?-1:stackStep(now,dir);
    if(next<0||next==now||t-last<170||arranging)return;
    last=t;prefs.stackTop=next;SetTimer(dock,22,900,nullptr); // saved once the wheel rests
    paintCard(next);if(!widgets[next])return;
    auto &a=cards[now],&b=cards[next];const float ms=motion::options.desktop?1:0,way=dir*30*widgetScale;
    b.quiet=a.quiet;a.dx=b.dx=0;a.dy=-way;b.dy=way;
    a.aim(false,150*ms);b.aim(true,230*ms);
    SetWindowPos(widgets[next],widgets[now],0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
    a.present(t);b.present(t);motion::frames.request();
}
void switchStack(int i){
    if(inStack(i))prefs.stack&=~(1<<i);
    else{
        if(stackTop()<0){prefs.stackX=prefs.widgetX[i];prefs.stackY=prefs.widgetY[i];} // the first one gives its place
        prefs.stack|=1<<i;prefs.stackTop=i;
    }
    prefs.save();
}
// The bar lies over windows and takes no space from them. Over a program it hides until the
// pointer touches the middle of the top edge, so window buttons in the corners stay free.
bool barWanted(double t){
    if(!prefs.panel||playerLayer.wanted)return false;
    if(menuOpen)return barLayer.wanted;
    if(full)return barOverFull();
    if(deskFront||startOpen||quickLayer.wanted||launcherLayer.wanted||(capsule.open&&!prefs.solo))return true;
    POINT p{};if(!screen::pointer(&p))return barLayer.wanted;
    float edge=barEdge(sw/scale)*scale;
    bool dragging=!barLayer.wanted&&(GetAsyncKeyState(VK_LBUTTON)&0x8000);
    if(!dragging&&p.x>=edge&&p.x<sw-edge&&p.y>=0&&p.y<(barLayer.wanted?barHeight()*scale:2))barUntil=t+leaveDelay;
    return t<barUntil;
}
// The glass of the dock and the bar. On the free desktop the picture comes from our own background.
// Over programs it is taken from the screen: before the window opens, or later with our windows left out.
RECT dockPlace(){return {layout.x,layout.y,layout.x+layout.w,layout.y+layout.h};}
RECT barPlace(){return {0,0,sw,int(ceil((barHeight()+10)*scale))};}
bool takeShot(shared_ptr<Shot>& to,shared_ptr<Shot> now){
    if(!now||(to&&to->x==now->x&&to->y==now->y&&to->w==now->w&&to->px==now->px))return false;
    to=move(now);return true;
}
// Whether Windows can leave our windows out of a picture of the screen. Before Windows 10 2004 it cannot,
// and later it may refuse. Then the dock must never be photographed while it is on the screen,
// or it shows itself in its own glass.
bool canLeaveOut=windowsBuild()>=19041;
shared_ptr<Shot> ownShot(RECT r,bool anyway=false){
    if(!(deskFront||anyway)||!prefs.wall||!wallpaper::state)return nullptr;
    auto& w=*wallpaper::state;lock_guard guard(w.lock);
    return w.image?Shot::from(w.image->pixels,w.w,w.h,r):nullptr;
}
bool leaveOut(bool on){
    const DWORD want=on?0x11:0;bool ok=true; // WDA_EXCLUDEFROMCAPTURE
    for(HWND w:{dock,bar,island})if(w){DWORD now=0;ok&=SetWindowDisplayAffinity(w,want)&&GetWindowDisplayAffinity(w,&now)&&now==want;}
    return ok;
}
// For a window that is about to open.
shared_ptr<Shot> openingShot(RECT r){
    auto shot=ownShot(r,!canLeaveOut);return shot||!canLeaveOut?shot:Shot::screen(r);
}
bool stopping();
void lookUnder(){
    KillTimer(dock,15);
    if(!looksUnder()||full||showingClock||stopping()||recorder::state.kind==recorder::Screen)return;
    if(auto shot=ownShot(dockPlace(),!canLeaveOut)){
        if(takeShot(dockShot,shot))paintDock();
        if(takeShot(barShot,ownShot(barPlace(),!canLeaveOut)))paintBar();
        return;
    }
    if(!canLeaveOut){ // no picture of our own: plain glass
        if(dockShot||barShot){dockShot.reset();barShot.reset();paintDock();paintBar();}
        return;
    }
    bool seen=(dockLayer.wanted&&IsWindowVisible(dock))||(barLayer.wanted&&IsWindowVisible(bar));
    if(!seen)return; // taken when it opens
    if(quickLayer.wanted||launcherLayer.wanted||menuOpen||deck.open||dockLayer.dirty||barLayer.dirty){SetTimer(dock,15,500,nullptr);return;}
    // The compositor needs a frame to leave our windows out.
    if(!leaveOut(true)){leaveOut(false);canLeaveOut=false;lookUnder();return;}
    SetTimer(dock,16,40,nullptr);
}
void tookUnder(){
    KillTimer(dock,16);
    bool d=dockLayer.wanted&&takeShot(dockShot,Shot::screen(dockPlace())),b=barLayer.wanted&&takeShot(barShot,Shot::screen(barPlace()));
    leaveOut(false);
    if(d)paintDock();
    if(b)paintBar();
}
void lookSoon(int ms){if(dock)SetTimer(dock,15,ms,nullptr);}
void revealBar(double t){
    if(showingClock)return;
    bool want=barWanted(t);
    if(want==barLayer.wanted){barLayer.present(t);return;}
    if(want&&looksUnder()&&!IsWindowVisible(bar)){
        if(takeShot(barShot,openingShot(barPlace())))paintBar();
    }
    if(want&&full)paintBar(); // nobody has painted it since the program went full screen
    barLayer.aim(want,motion::options.desktop?(want?250:130):0);barLayer.present(t);
    capsule.changed=true;paintCapsule(t);motion::frames.request();
}
bool stopping(){
    if(WaitForSingleObject(stopEvent,0)==WAIT_OBJECT_0)return true;
    if(!exists(stopFile))return false;
    SetEvent(stopEvent);return true;
}
void fitDesktop(bool enter=false){
    if(stopping())return;
    if(widgetDrag.index>=0)finishDragging(widgets[widgetDrag.index]);
    hideVolume();
    sw=screen::width();sh=screen::height();
    scale=min({screen::dpi()/96.f,sw/760.f,sh/420.f});
    roomScale=min({scale*screen::relative(),sw/530.f,sh/560.f});if(!screen::second)widgetScale=roomScale;
    bool hidden=taskbar(prefs.hideTask);
    usableBottom=hidden?sh:min(sh,int(screen::work().bottom)-screen::here.y);
    layout.fit(sw,sh,usableBottom,scale);
    dockLayer.set(dock,layout.x,layout.y,layout.w,layout.h);
    dockLayer.dy=prefs.side?0:layout.h*.69f;
    dockLayer.dx=prefs.side==1?layout.w*.69f:prefs.side==2?-layout.w*.69f:0;
    if(enter){
        double t=motion::now();
        dockLayer.reveal.snap(0);dockLayer.wanted=false;
        layout.enter(t);moveDock();
        holdDock=t+1800;
    }
    hideTip(true);
    if(prefs.autoHide||prefs.panel||any_of(begin(prefs.corner),end(prefs.corner),[](int a){return a!=0;}))SetTimer(dock,5,pollRate=48,nullptr);else KillTimer(dock,5);
    if(!arranging&&(!plan.changed||plan.sw!=sw||plan.sh!=sh||plan.top!=minY()||plan.bottom!=usableBottom))fillPlan();
    paintBar();paintDock();paintWidgets();lookSoon(60);
}
void revealDock(){
    if(full||showingClock)return;
    double t=motion::now();
    bool reveal=!playerLayer.wanted;
    if(reveal&&prefs.autoHide&&!startOpen&&!launcherLayer.wanted&&t>=holdDock&&dragIndex<0){
        POINT pt{};if(!screen::pointer(&pt))return;
        bool atEdge=peek.item>=0||layout.atEdge(pt,sw,sh,usableBottom,dockLayer.wanted);
        if(atEdge)hideAfter=t+leaveDelay;
        reveal=atEdge||t<hideAfter;
    }
    if(reveal!=dockLayer.wanted&&!reveal)hideTip();
    if(reveal&&!dockLayer.wanted&&prefs.glass&&!IsWindowVisible(dock)){
        if(takeShot(dockShot,openingShot(dockPlace())))paintDock();
    }
    dockLayer.aim(reveal,motion::options.dock?(reveal?280:150):0);
    dockLayer.present(t);
}
// Win+D minimises only windows that have a minimise box. For the rest, such as a
// borderless game, Explorer lifts the desktop above them, and the next opened window
// or Start uncovers them again. Minimise those too, and put them back on the next Win+D.
struct ShowDesktop {
    HWND raised=nullptr;
    vector<HWND> tucked;
    bool first=false,held=true;
    ULONGLONG undo=0;
    struct Scan {HWND desk;bool below=false,any=false;vector<HWND> open;HWND top=nullptr;};
    static BOOL CALLBACK visit(HWND w,LPARAM arg){
        auto& s=*reinterpret_cast<Scan*>(arg);
        if(w==s.desk){s.below=true;return TRUE;}
        if(!s.below||!IsWindowVisible(w)||GetWindow(w,GW_OWNER)||(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))return TRUE;
        DWORD pid=0;GetWindowThreadProcessId(w,&pid);
        wchar_t type[64]{};GetClassNameW(w,type,64);
        RECT r{};
        if(pid==GetCurrentProcessId()||!wcscmp(type,L"WorkerW")||!wcscmp(type,L"Progman")||!wcscmp(type,L"Shell_TrayWnd")||
           !GetWindowRect(w,&r)||IsRectEmpty(&r))return TRUE;
        DWORD cloaked=0;DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof(cloaked));
        if(cloaked)return TRUE;
        s.any=true;
        if(!s.top)s.top=w;
        if(!IsIconic(w))s.open.push_back(w);
        return TRUE;
    }
    void update(HWND active,bool desktop){
        if(!raised&&!desktop)return;
        Scan s{raised?raised:active};EnumWindows(visit,LPARAM(&s));
        if(s.any){
            if(!raised){raised=s.desk;tucked.clear();undo=0;held=true;}
            for(auto w:s.open)if(find(tucked.begin(),tucked.end(),w)==tucked.end()&&ShowWindowAsync(w,SW_SHOWMINNOACTIVE)){
                if(tucked.empty()){first=w==s.top;SetTimer(dock,10,20,nullptr);}
                tucked.push_back(w);
            }
        }else if(raised){
            raised=nullptr;KillTimer(dock,10);
            // The desktop went down: by Win+D again, or because something was opened.
            if(undo&&GetTickCount64()-undo<1500)for(size_t i=tucked.size();i--;)
                if(IsIconic(tucked[i]))ShowWindowAsync(tucked[i],!i&&first?SW_RESTORE:SW_SHOWNOACTIVATE);
            tucked.clear();
        }
    }
    // Runs only while something is tucked. The press that raised the desktop does not count.
    void watch(){
        auto down=[](int key){return (GetAsyncKeyState(key)&0x8000)!=0;};
        bool now=down('D')&&(down(VK_LWIN)||down(VK_RWIN));
        if(now&&!held)undo=GetTickCount64();
        held=now;
    }
} showDesktop;
void raiseEditor();
void endArrange(bool save);
void takeFocus(HWND w);
void showLauncher();
void invoke(int id,bool dbl=false);
void evening(bool now);
void emojiPanel();
void perform(int order);
void keepSettings();
void returnSettings();
void addEvent(Moment day);
void alarmMenu();
void showQuick(bool search,int page=0);
void flip(Flag f);
static bool above(HWND window,HWND other){
    int n=0;
    for(HWND h=GetWindow(window,GW_HWNDNEXT);h&&n<4000;h=GetWindow(h,GW_HWNDNEXT),n++)if(h==other)return true;
    return false;
}
// A window of a program that the user can see: not minimised, not a helper or a click-through overlay.
static bool programWindow(HWND w){
    if(!IsWindowVisible(w)||IsIconic(w)||(GetWindowLongPtrW(w,GWL_EXSTYLE)&(WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT))||
       !GetWindowTextLengthW(w))return false;
    DWORD cloaked=0;DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof(cloaked));
    RECT r{},seen{},all{screen::here.x,screen::here.y,screen::here.x+sw,screen::here.y+sh};
    return !cloaked&&GetWindowRect(w,&r)&&IntersectRect(&seen,&r,&all);
}
// Clicking the desktop next to an open window gives the desktop the focus, but the window is still there.
static bool programOver(HWND desk){
    struct Look {HWND desk;bool found=false;} look{desk};
    EnumWindows([](HWND w,LPARAM arg)->BOOL{
        auto& s=*reinterpret_cast<Look*>(arg);
        return w!=s.desk&&!(s.found=programWindow(w));
    },LPARAM(&look));
    return look.found;
}
// What is in front on our own monitor. The window that has the focus may be on another one.
static HWND frontHere(HWND active){
    if(!screen::many()||!active)return active;
    wchar_t type[64]{};GetClassNameW(active,type,64);
    const bool desk=active==GetShellWindow()||!wcscmp(type,L"WorkerW")||!wcscmp(type,L"Progman");
    if(!desk&&screen::mine(active))return active;
    struct Look {HWND desk;HWND found=nullptr;} look{desk?active:nullptr};
    EnumWindows([](HWND w,LPARAM arg)->BOOL{
        auto& s=*reinterpret_cast<Look*>(arg);if(w==s.desk)return FALSE; // Win+D has raised it above the programs
        if(programWindow(w)&&screen::mine(w))s.found=w;
        return !s.found;
    },LPARAM(&look));
    return look.found?look.found:desk?active:GetShellWindow();
}
// A program that covers a whole monitor, whichever it is.
static bool covers(HWND w,const RECT& all){
    wchar_t type[64]{};GetClassNameW(w,type,64);RECT r{};
    return w&&w!=GetShellWindow()&&!IsZoomed(w)&&wcscmp(type,L"WorkerW")&&wcscmp(type,L"Progman")&&wcscmp(type,L"Shell_TrayWnd")&&wcscmp(type,otherTray)&&
        wcsncmp(type,L"MacDesktop.",11)&&GetWindowRect(w,&r)&&r.left<=all.left&&r.top<=all.top&&r.right>=all.right&&r.bottom>=all.bottom;
}
bool gameAway=false; // a full-screen program has the focus on another monitor
void syncTray();
void refitDock();
int wallMinute=-1; // the light the background was last drawn in
int wallScene=0;   // and its picture
void liveWall();
void lookSoon(int ms);
void setWallpaper(bool report=false){
    lookSoon(80);
    wallMinute=dayMinute();wallScene=wallNow();
    auto& film=walls::player;
    if(!prefs.wall){film.halt();wallpaper::hide();return;}
    const int w=screen::width(),h=screen::height();
    const bool moving=wallScene==3&&prefs.on[MovingWall]&&walls::moves(Canvas::ownName);
    // A film that already plays goes on: only the still pictures follow the time of day.
    if(moving&&film.name==Canvas::ownName&&film.to&&film.to==wallpaper::state&&IsWindow(film.to->window)&&film.to->w==w&&film.to->h==h)return;
    film.halt();
    if(!wallpaper::show(landscapes[wallScene],w,h,wallMinute)){
        if(!report)return;
        prefs.wall=false;prefs.save();
        warn(ru(L"Не удалось показать фон поверх обоев на этой версии Windows. Обычные обои не изменены."));
    }else if(moving){film.start(Canvas::ownName,wallpaper::state);liveWall();}
    if(prefs.on[WallAccent]&&wallpaper::state&&wallpaper::state->image){
        auto& s=*wallpaper::state;wallAccent=liveliest(static_cast<uint32_t*>(s.image->pixels),s.w,s.h);redraw();
    }
}
// Whether the windows of programs leave any of the background in sight.
static bool wallSeen(){
    RECT r=screen::work();const double all=double(r.right-r.left)*(r.bottom-r.top);
    HRGN rest=CreateRectRgnIndirect(&r);
    EnumWindows([](HWND w,LPARAM arg)->BOOL{
        wchar_t type[32]{};GetClassNameW(w,type,32);
        if((!wcscmp(type,L"Progman")||!wcscmp(type,L"WorkerW"))&&IsWindowVisible(w))return FALSE; // Win+D has raised it above the rest
        // A layered window may be see-through.
        if(!programWindow(w)||((GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_LAYERED)&&!IsZoomed(w)))return TRUE;
        RECT b{};if(FAILED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&b,sizeof(b))))GetWindowRect(w,&b);
        HRGN one=CreateRectRgnIndirect(&b);CombineRgn(HRGN(arg),HRGN(arg),one,RGN_DIFF);DeleteObject(one);return TRUE;
    },LPARAM(rest));
    double left=0;vector<BYTE> data(GetRegionData(rest,0,nullptr));
    if(!data.empty()&&GetRegionData(rest,DWORD(data.size()),reinterpret_cast<RGNDATA*>(data.data()))){
        auto d=reinterpret_cast<RGNDATA*>(data.data());auto b=reinterpret_cast<RECT*>(d->Buffer);
        for(DWORD i=0;i<d->rdh.nCount;i++)left+=double(b[i].right-b[i].left)*(b[i].bottom-b[i].top);
    }
    DeleteObject(rest);return left>all*.03;
}
// The moving background runs only while somebody can see it.
void liveWall(){
    static bool running=false;SYSTEM_POWER_STATUS power{};
    const bool seen=prefs.wall&&(prefs.on[LiveWall]||!walls::player.name.empty())&&!full&&!(gameAway&&prefs.on[GameMode])&&!showingClock&&!locked&&(!GetSystemPowerStatus(&power)||power.ACLineStatus!=0)&&(deskFront||wallSeen());
    walls::player.paused=!seen;
    const bool want=seen&&prefs.on[LiveWall]&&walls::player.name.empty();
    if(want==running)return;
    running=want;if(want)SetTimer(dock,17,33,nullptr);else KillTimer(dock,17);
}
// In a game the program steps back: a lower priority, no spare memory. It must still answer to the Win key.
void gameMode(bool on){
    static bool active=false;on=on&&prefs.on[GameMode];if(on==active)return;
    active=on;SetPriorityClass(GetCurrentProcess(),on?BELOW_NORMAL_PRIORITY_CLASS:NORMAL_PRIORITY_CLASS);
    if(on){workImage.reset();dockShot.reset();barShot.reset();quickShot.reset();SetProcessWorkingSetSize(GetCurrentProcess(),SIZE_T(-1),SIZE_T(-1));}
}
void replay(){
    if(full||showingClock)return;
    islandLayer.cancel();capsule.unfold(false);
    for(auto& card:cards)card.cancel();
    barLayer.cancel();
    fitDesktop(true);
}
void updateWindows(){
    if(!ready||stopping()||greeting)return;
    HWND active=GetForegroundWindow();
    wchar_t type[100]{};GetClassNameW(active,type,100);
    auto isDesk=[&]{return active==GetShellWindow()||!wcscmp(type,L"WorkerW")||!wcscmp(type,L"Progman");};
    if(!screen::second)showDesktop.update(active,isDesk());
    gameAway=false;
    if(screen::many()&&active){
        MONITORINFO m{sizeof(m)};
        gameAway=prefs.hideFull&&!screen::mine(active)&&GetMonitorInfoW(MonitorFromWindow(active,MONITOR_DEFAULTTONEAREST),&m)&&covers(active,m.rcMonitor);
        active=frontHere(active);GetClassNameW(active,type,100);
    }
    // Start, search, Alt+Tab and our own menus are passing overlays: keep the previous program.
    DWORD owner=0;GetWindowThreadProcessId(active,&owner);
    bool overlay=!wcscmp(type,L"Windows.UI.Core.CoreWindow")||!wcscmp(type,L"XamlExplorerHostIslandWindow")||
        !wcscmp(type,L"MultitaskingViewFrame")||!wcscmp(type,L"ForegroundStaging")||!wcscmp(type,L"Shell_TrayWnd")||!wcscmp(type,otherTray)||
        (owner==GetCurrentProcessId()&&active!=settings&&active!=clockWindow&&active!=notes::window.w&&active!=calc::window.w);
    if((overlay||!active)&&previousActive&&IsWindow(previousActive)&&!IsIconic(previousActive)){
        active=previousActive;GetClassNameW(active,type,100);
    }
    if(active&&active==playerWindow){active=GetShellWindow();GetClassNameW(active,type,100);} // our player is not a full-screen program
    bool desktop=isDesk();
    deskChosen=desktop||!active;
    deskFront=(desktop||!active||(overlay&&active!=previousActive))&&!programOver(desktop?active:GetShellWindow());
    static bool wasDesk=false;bool backing=wasDesk!=deskFront;wasDesk=deskFront;
    bool wasFull=full;
    full=prefs.hideFull&&active&&!desktop&&covers(active,{screen::here.x,screen::here.y,screen::here.x+sw,screen::here.y+sh});
    gameMode(full||gameAway);liveWall();
    shade.follow(prefs.on[DimOthers]&&!full&&!showingClock&&!desktop&&!deskFront&&!IsIconic(active)&&!deck.open?active:nullptr,sw,sh,motion::options.desktop);
    bool changed=previousActive!=active;
    if(changed||backing)lookSoon(320);
    if(changed){
        explorerFront=!wcscmp(type,L"CabinetWClass");
        previousActive=active;
        // Explorer may still be raising the desktop. Look again once it has settled.
        SetTimer(dock,8,140,nullptr);
        notesApp=active&&active==notes::window.w;
        ownApp=desktop||active==settings||active==notes::window.w;
        activeName=desktop?ru(L"Рабочий стол"):active==notes::window.w?ru(L"Заметки"):
            active&&active==calc::window.w?ru(L"Калькулятор"):L"MacDesktop";
        if(!ownApp&&active&&active!=calc::window.w){
            DWORD pid=0;GetWindowThreadProcessId(active,&pid);
            if(auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid)){
                wchar_t buf[1024];DWORD len=1024;
                if(QueryFullProcessImageNameW(process,0,buf,&len)){
                    activeName=fs::path(buf).stem().wstring();
                    if(!activeName.empty())CharUpperBuffW(activeName.data(),1);
                    if(activeName==L"Explorer")activeName=ru(L"Проводник");
                }
                CloseHandle(process);
            }
        }
        if(!full)paintBar();
    }
    double t=motion::now();
    bool desktopAnim=motion::options.desktop;
    if(full&&!wasFull&&prefs.islandFull&&island)
        SetWindowPos(island,HWND_TOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
    if(arranging){if(showingClock||full)endArrange(false);else raiseEditor();}
    if(showingClock||full){
        // Our Win menu may lie over a game. It closes itself when it loses the focus.
        if(!full)closeLauncher(true);
        if(showingClock||!wasFull)closeQuick(true);
        hideVolume();paintCapsule(t);
        int ms=full||!desktopAnim?0:190;
        if(!full||!prefs.panel||!barOverFull())barLayer.aim(false,ms);
        dockLayer.aim(false,ms);
        for(auto* element:{&barLayer,&dockLayer})element->present(t);
        for(auto& card:cards){card.aim(false,ms);card.present(t);}
        hideTip(true);closePeek();
        if(full){
            fold.clear();transition.finish();
            showingClock=false;clockLayer.cancel();clockLayer.image.reset();powerLayer.cancel();
        }
        dockMoving=barMoving=false;layout.reset();
        return;
    }
    if(wasFull){paintDock();paintBar();paintWidgets();}
    if(prefs.hideTask&&IsWindowVisible(ownTray())&&!stopping())taskbar(true);
    revealDock();revealBar(t);
    paintCapsule(t);calmCards();
    for(int j=0;j<WidgetKinds;j++){
        HWND widget=widgets[j];if(!widget)continue;
        auto& layer=cards[j];
        bool first=!IsWindowVisible(widget);
        bool on=prefs.widgets&&widgetShown(j);
        layer.aim(on,desktopAnim?(on?390:220):0,on?float(45+60*min(j,4)):0.f);
        layer.present(t);
        if(!on||arranging)continue;
        auto place=[&](HWND after){SetWindowPos(widget,after,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);};
        // Win+D lifts the desktop over the widgets. HWND_TOP is ignored for a background
        // program, but passing through the topmost band is not.
        if(desktop&&!above(widget,active)){place(HWND_TOPMOST);place(HWND_NOTOPMOST);}
        else if(first||(changed&&!desktop))place(HWND_BOTTOM);
    }
}
void clockPaint(){
    clockLayer.set(clockWindow,0,0,sw,sh);
    auto& c=*clockLayer.image;
    c.begin();screensaver(c,sw,sh,username);
    if(c.end())clockLayer.present(motion::now());
    drop(c.lake);
}
void drawPower(){
    float k=min(sw/1200.f,sh/800.f);
    int w=ceil(PowerRow::width*k),h=ceil(PowerRow::height*k);
    powerLayer.set(powerWindow,(sw-w)/2,sh-lround(160*k),w,h);powerLayer.dy=22*k;
    auto& c=*powerLayer.image;c.begin();
    {Transform tr(c,at(0,0,k));powerRow.draw(c);}
    if(c.end())powerLayer.present(motion::now());
}
// The first start. The word is written on a small window of its own: the picture under it is drawn only once.
HWND helloBack=nullptr,helloFront=nullptr;
motion::Layer helloWall,helloWord;
double helloFrom=0;
void takeFocus(HWND w);
void drawHello(double t){
    const float k=min({sw/1067.f,sh/600.f,3.f});
    const int w=ceil(Greeting::width*k),h=ceil(Greeting::height*k);
    helloWord.set(helloFront,(sw-w)/2,(sh-h)/2-lround(18*k),w,h);
    auto& c=*helloWord.image;c.begin();
    {Transform tr(c,at(0,0,k));Greeting::draw(c,motion::options.desktop?float(t-helloFrom):Greeting::ready);}
    c.end();
}
void startHello(){
    if(greeting||full||showingClock||arranging||screen::second)return;
    if(!helloBack)helloBack=layer(L"MacDesktop Hello",true,false);
    if(!helloFront&&helloBack)helloFront=layer(L"MacDesktop Hello Word",true,true,false,helloBack);
    if(!helloFront)return;
    closeQuick(true);closeLauncher(true);capsule.unfold(false);hideVolume();
    const double t=motion::now();greeting=true;helloFrom=t+600;
    helloWall.set(helloBack,0,0,sw,sh);Greeting::behind(*helloWall.image);
    helloWall.aim(true,motion::options.desktop?420:0);helloWall.present(t);
    drawHello(t);helloWord.aim(true,0);helloWord.present(t);
    SetTimer(helloBack,1,UINT(600+Greeting::all),nullptr); // it goes away by itself: nothing may lock the user out
    if(!prefs.greeted){prefs.greeted=true;prefs.save();}
    takeFocus(helloBack);motion::frames.request();
}
void endHello(bool now=false){
    if(!greeting)return;
    greeting=false;KillTimer(helloBack,1);
    const double t=motion::now();
    for(auto* layer:{&helloWord,&helloWall}){layer->aim(false,now||!motion::options.desktop?0:520);layer->present(t);}
    if(!now)replay();
    updateWindows();motion::frames.request();
}
void helloFrame(double t){
    if(!helloFront)return;
    if(greeting&&motion::options.desktop){drawHello(t);motion::frames.request();}
    helloWall.present(t);helloWord.present(t);
    if(greeting||helloWall.dirty||helloWord.dirty)return;
    helloWord={};helloWall={};
    for(HWND* w:{&helloFront,&helloBack})DestroyWindow(exchange(*w,nullptr));
}
LRESULT helloProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    if(msg==WM_CLOSE||msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN||msg==WM_KEYDOWN||msg==WM_TIMER||
       (msg==WM_ACTIVATEAPP&&!a&&motion::now()>helloFrom+900)){endHello();return 0;}
    return DefWindowProcW(w,msg,a,b);
}
bool heard=false; // the process of another monitor asks for it: no answer is needed
void drawPlayer(){
    if(!playerWindow)return;
    playerLayer.set(playerWindow,0,0,sw,sh);auto& c=*playerLayer.image;c.begin();stage.draw(c,capsule);
    if(c.end())playerLayer.present(motion::now());
}
void showPlayer(){
    if(playerLayer.wanted||showingClock)return;
    if(!playerWindow&&!(playerWindow=layer(L"MacDesktop Player",true,false)))return;
    capsule.unfold(false);closeQuick(true);closeLauncher(true);hideVolume();hideTip(true);closePeek();
    readLoud();transport::detail(true);stage.forget();drawPlayer();
    playerLayer.aim(true,motion::options.desktop?260:0);playerLayer.present(motion::now());
    SetWindowPos(playerWindow,HWND_TOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE);
    SetForegroundWindow(playerWindow);SetFocus(playerWindow);SetTimer(playerWindow,1,500,nullptr); // the position moves on
    capsule.changed=true;revealDock();revealBar(motion::now());motion::frames.request();
}
void hidePlayer(bool immediate){
    if(!playerLayer.wanted)return;
    KillTimer(playerWindow,1);transport::detail(false);
    if(GetCapture()==playerWindow)ReleaseCapture();
    playerLayer.aim(false,immediate||!motion::options.desktop?0:200);playerLayer.present(motion::now());
    capsule.changed=true;motion::frames.request();updateWindows();lookSoon(320); // the glass has seen the player going away
}
LRESULT playerProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,stage.hot>0?IDC_HAND:IDC_ARROW));return TRUE;}
    if(!playerLayer.wanted)return DefWindowProcW(w,msg,a,b);
    auto& song=capsule.song;const float x=coordX(b);
    auto place=[&]{stage.wanted=max(0.f,stage.along(FullPlayer::Line,x))*song.duration;};
    if(msg==WM_CLOSE||(msg==WM_KEYDOWN&&a==VK_ESCAPE)){hidePlayer();return 0;}
    if(msg==WM_ACTIVATE&&LOWORD(a)==WA_INACTIVE){PostMessageW(w,WM_APP+1,0,0);return 0;}
    if(msg==WM_APP+1){
        // Another monitor may be used meanwhile.
        if(HWND front=GetForegroundWindow();front!=w&&(!front||!screen::many()||screen::mine(front)))hidePlayer();
        return 0;
    }
    if(msg==WM_KEYDOWN){
        if(a==VK_SPACE)transport::request(transport::Toggle,song);
        else if(a==VK_LEFT)transport::request(transport::Previous,song);
        else if(a==VK_RIGHT)transport::request(transport::Next,song);
        else if(a==VK_UP||a==VK_DOWN)turnLoud(MAKEWPARAM(0,a==VK_UP?120:-120));
        return 0;
    }
    if(msg==WM_MOUSEWHEEL){turnLoud(a);return 0;}
    if(msg==WM_TIMER){if(stage.pressed<0)drawPlayer();return 0;}
    if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
        if(msg==WM_MOUSEMOVE)hoverWatch(w);
        if(stage.pressed==FullPlayer::Line&&msg==WM_MOUSEMOVE){place();drawPlayer();return 0;}
        if(stage.pressed==FullPlayer::Loud&&msg==WM_MOUSEMOVE){
            if(const float v=stage.along(FullPlayer::Loud,x);abs(v-capsule.loud)>=.004f){setLoud(v);drawPlayer();}
            return 0;
        }
        const int id=msg==WM_MOUSELEAVE?-1:stage.hit(x,coordY(b));
        if(id!=stage.hot){stage.hot=id;drawPlayer();}
        return 0;
    }
    if(msg==WM_LBUTTONDOWN){
        stage.pressed=stage.hit(x,coordY(b));if(stage.pressed<0)return 0;
        SetCapture(w);
        if(stage.pressed==FullPlayer::Line)place();
        if(stage.pressed==FullPlayer::Loud)setLoud(stage.along(FullPlayer::Loud,x));
        drawPlayer();return 0;
    }
    if(msg==WM_CAPTURECHANGED){stage.pressed=-1;stage.wanted=-1;return 0;}
    if(msg==WM_LBUTTONUP){
        const int id=stage.pressed;const double to=stage.wanted;stage.pressed=-1;stage.wanted=-1;
        if(GetCapture()==w)ReleaseCapture();
        if(id==FullPlayer::Line&&song.seek){
            song.position=to;song.sampled=GetTickCount64(); // shown at once, the player answers a moment later
            transport::request(transport::Seek,song,to);
        }else if(id>0&&id==stage.hit(x,coordY(b))){
            if(id==FullPlayer::Close){hidePlayer();return 0;}
            if(id==FullPlayer::Mute)switchMute();
            else if(id>=transport::Previous&&id<=transport::Next)transport::request(id,song);
        }
        drawPlayer();return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
void clockMode(bool value){
    if(value==showingClock)return;
    if(value){endHello(true);hidePlayer(true);}
    showingClock=value;if(!heard)screen::tell(value?screen::ClockOn:screen::ClockOff); // on all monitors at once
    if(value){fold.clear();clockPaint();powerRow.hot=-1;drawPower();}
    else {paintBar();paintDock();paintWidgets();}
    clockLayer.aim(value,motion::options.desktop?(value?470:290):0);
    clockLayer.present(motion::now());
    powerLayer.aim(value,motion::options.desktop?(value?420:150):0,value&&motion::options.desktop?180:0);
    powerLayer.present(motion::now());
    if(value)SetForegroundWindow(clockWindow);
    else if(!clockLayer.dirty)clockLayer.image.reset();
    updateWindows();
}
void drawArrange(){
    arrangeLayer.set(arrangeWindow,0,0,sw,sh);
    auto& c=*arrangeLayer.image;c.begin();
    {Transform tr(c,at(0,0,scale));arrangePanel.draw(c,sw/scale,sh/scale);}
    if(c.end())arrangeLayer.present(motion::now());
}
void raiseEditor(){
    for(auto w:widgets)if(w&&!above(w,arrangeWindow))
        SetWindowPos(w,HWND_TOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
}
void takeFocus(HWND w);
bool hadWidgets=true; // cancelling the editor must not leave hidden widgets switched on
void startArrange(){
    if(arranging||full||showingClock||!arrangeWindow)return;
    if(!plan.changed)fillPlan();
    hadWidgets=exchange(prefs.widgets,true);arranging=true;arrangePanel.hot=-1;
    if(IsWindowVisible(settings)&&!IsIconic(settings))ShowWindow(settings,SW_MINIMIZE);
    closeQuick(true);closeLauncher(true);capsule.unfold(false);hideVolume();
    drawArrange();arrangeLayer.aim(true,motion::options.desktop?220:0);arrangeLayer.present(motion::now());
    takeFocus(arrangeWindow);
    paintWidgets(false,true);updateWindows();motion::frames.request();
}
void endArrange(bool save){
    if(!arranging)return;
    if(widgetDrag.index>=0)finishDragging(widgets[widgetDrag.index]);
    if(save)savePlan();else prefs.widgets=hadWidgets;
    arranging=false;fillPlan();
    arrangeLayer.aim(false,motion::options.desktop?160:0);arrangeLayer.present(motion::now());
    for(auto w:widgets)if(w)for(HWND after:{HWND_NOTOPMOST,HWND_BOTTOM})
        SetWindowPos(w,after,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
    paintWidgets(false,true);redraw();motion::frames.request();
}
void arrangeAction(int id){
    if(id<0||!arranging)return;
    if(id==1){fillPlan(true);paintWidgets(false,true);return;}
    endArrange(id==0);
    if(IsIconic(settings)){ShowWindow(settings,SW_RESTORE);takeFocus(settings);}
    updateWindows();
}
LRESULT arrangeProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE; // a click must not lift the dimmed screen over the widgets
    if(!arranging)return DefWindowProcW(w,msg,a,b);
    int id=msg==WM_MOUSELEAVE?-1:ArrangePanel::hit(coordX(b)/scale,coordY(b)/scale,sw/scale,sh/scale);
    if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
        if(msg==WM_MOUSEMOVE){hoverWatch(w);SetCursor(LoadCursorW(nullptr,id<0?IDC_ARROW:IDC_HAND));}
        if(id!=arrangePanel.hot){arrangePanel.hot=id;drawArrange();}
        return 0;
    }
    if(msg==WM_LBUTTONUP){arrangeAction(id);return 0;}
    if(msg==WM_CLOSE||(msg==WM_KEYDOWN&&a==VK_ESCAPE)){arrangeAction(2);return 0;}
    if(msg==WM_KEYDOWN&&a==VK_RETURN){arrangeAction(0);return 0;}
    return DefWindowProcW(w,msg,a,b);
}
void changePage(Page p){
    if(p==WidgetsPage)fillPlan();
    if(IsWindowVisible(settings)&&!IsIconic(settings)&&p!=spaceUI.page)
        transition.start(workImage,p>spaceUI.page?1:-1);
    spaceUI.switchTo(p);
    redraw();
}
void fadeWindow(double t,bool finish=false){
    if(!openingWindow)return;
    if(!finish&&opening.active(t)){
        float f=opening.progress(t);
        float alpha=fold.returning?motion::smooth((f-.78f)/.14f):motion::ease(f);
        SetLayeredWindowAttributes(settings,0,max<BYTE>(1,BYTE(255*alpha)),LWA_ALPHA);
        motion::frames.request();
    }else{
        SetLayeredWindowAttributes(settings,0,255,LWA_ALPHA);
        SetWindowLongPtrW(settings,GWL_EXSTYLE,GetWindowLongPtrW(settings,GWL_EXSTYLE)&~LONG_PTR(WS_EX_LAYERED));
        openingWindow=false;redraw();
    }
}
void foldWindow(bool returning=false);
void showSpace(Page p){
    fold.clear();
    bool hidden=!IsWindowVisible(settings)||IsIconic(settings);
    bool resume=IsIconic(settings)&&spaceUI.page==p;
    if(!resume)changePage(p);
    if(hidden){
        bool unfold=IsIconic(settings)&&motion::options.fold&&!full;
        if((motion::options.panels||unfold)&&!full){
            openingWindow=true;opening.play(motion::now(),0,1,265);
            SetWindowLongPtrW(settings,GWL_EXSTYLE,GetWindowLongPtrW(settings,GWL_EXSTYLE)|WS_EX_LAYERED);
            fadeWindow(motion::now());
        }
        if(unfold){
            BOOL off=TRUE;
            DwmSetWindowAttribute(settings,DWMWA_TRANSITIONS_FORCEDISABLED,&off,sizeof(off));
        }
        ShowWindow(settings,SW_RESTORE);
        if(unfold){
            BOOL off=FALSE;
            DwmSetWindowAttribute(settings,DWMWA_TRANSITIONS_FORCEDISABLED,&off,sizeof(off));
            redraw();UpdateWindow(settings);
            foldWindow(true);
        }
    }
    SetForegroundWindow(settings);redraw();
}
void foldWindow(bool returning){
    if(!returning)fadeWindow(motion::now(),true);
    if(!motion::options.fold||!workImage||full||showingClock||IsIconic(settings)||!IsWindowVisible(settings))return;
    fold.clear();
    int item=spaceUI.page==Manager?Files:spaceUI.page==Library?Apps:spaceUI.page==AlbumsPage?Photos:Settings;
    int j=find(order.begin(),order.end(),item)-order.begin();
    if(j>=int(order.size()))j=find(order.begin(),order.end(),int(Settings))-order.begin(); // taken out of the dock
    Box icon=layout.hits[j];
    POINT pt{};ClientToScreen(settings,&pt);
    Box from{float(pt.x-screen::here.x),float(pt.y-screen::here.y),float(workImage->width),float(workImage->height)};
    Box to{layout.x+icon.x+(icon.w-layout.size)*.5f,layout.y+icon.y+(icon.h-layout.size)*.5f,layout.size,layout.size};
    if(!fold.prepare(*workImage,from,to,prefs.side))return;
    double t=motion::now();holdDock=t+motion::options.duration(780);
    revealDock();
    fold.returning=returning;
    fold.amount.play(t,0,1,returning?425:475);
    if(returning)opening=fold.amount;
    fold.frame(t);
}
void menuTheme();
void theme(){
    menuTheme();darkTitle(settings,prefs.dark);
}
void apply(){
    prefs.save();syncTray();theme();notes::window.redraw();calc::window.redraw();fitDesktop();updateWindows();redraw();
}
wstring browserPath(){
    wchar_t buf[1024];DWORD bytes=sizeof(buf);
    const wchar_t* path=L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\chrome.exe";
    if(RegGetValueW(HKEY_CURRENT_USER,path,nullptr,RRF_RT_REG_SZ,nullptr,buf,&bytes)==0||
        (bytes=sizeof(buf),RegGetValueW(HKEY_LOCAL_MACHINE,path,nullptr,RRF_RT_REG_SZ,nullptr,buf,&bytes)==0))return buf;
    return L"msedge.exe";
}
void startItem(int i);
void openNote(int index);
void launchItem(int i){
    if(i<0||i>=Count+int(pins.size()))return;
    hideTip();closePeek();
    double now=motion::now();
    auto& open=itemWindows[i];
    erase_if(open,[](HWND w){return !IsWindow(w)||!IsWindowVisible(w);});
    layout.jump(find(order.begin(),order.end(),i)-order.begin(),now,open.empty()&&i>=Count);
    holdDock=now+motion::options.duration(720);moveDock();
    if(!open.empty()){
        HWND w=open.front();
        if(IsIconic(w))ShowWindowAsync(w,SW_RESTORE);
        SetForegroundWindow(w);return;
    }
    startItem(i);
}
void shoot(bool pick);
// Opens the item anew, even when it already has a window.
void startItem(int i){
    if(i>=Count){openPath(pins[i-Count].target);return;}
    auto shellFolder=[](int index){
        if(prefs.on[UseExplorer]){openFolder(spaceUI.folders[index]);return;}
        showSpace(Manager);spaceUI.navigate(spaceUI.folders[index]);redraw();
    };
    switch(i){
    case Files:if(prefs.on[UseExplorer])openPath(L"explorer.exe");else showSpace(Manager);break;
    case Apps:showSpace(Library);break;
    case Web:openPath(browserPath());break;
    case Editor:openPath(L"notepad.exe");break;
    case Mail:openPath(L"mailto:");break;
    case Clock:clockMode(true);break;
    case Photos:showSpace(AlbumsPage);break;
    case Camera:openPath(L"microsoft.windows.camera:");break;
    case Calendar:showQuick(false,Quick::Month);break;
    case Account:openPath(L"ms-settings:yourinfo");break;
    case Tasks:openPath(L"taskmgr.exe");break;
    case Notes:openNote(-1);break;
    case Music:shellFolder(5);break;
    case Videos:shellFolder(6);break;
    case Paint:openPath(L"mspaint.exe");break;
    case Calc:calc::window.show();takeFocus(calc::window.w);break;
    case Capture:shoot(false);break;
    case Store:openPath(L"ms-windows-store:");break;
    case Terminal:if(INT_PTR(ShellExecuteW(nullptr,L"open",L"wt.exe",nullptr,nullptr,SW_SHOWNORMAL))<=32)openPath(L"powershell.exe");break; // Windows 10 has no wt
    case Windows:openPath(L"ms-settings:");break;
    case Settings:
        showSpace(IsIconic(settings)&&spaceUI.page!=Library&&spaceUI.page!=Manager&&spaceUI.page!=AlbumsPage
            ?spaceUI.page:Appearance);
        break;
    case Downloads:shellFolder(2);break;
    case Bin:openPath(L"shell:RecycleBinFolder");break;
    }
}
// The places of the dock have changed: keep them and lay the dock out again.
void dockChanged(){
    saveOrder(prefs.dockSet);
    badges.fill(0);for(auto& list:itemWindows)list.clear();
    running.fill(false);previousActive=nullptr; // the next look finds the windows of the new places
    closePeek();hideTip(true);fitDesktop();updateWindows();redraw();
}
// One picture for the first button of the bar, kept small beside the settings.
wstring logoPath(){return root+L"\\logo.png";}
void loadLogo(){logoPicture=exists(logoPath())?Thumbs::load(logoPath(),64):nullptr;}
bool chooseLogo(){
    wchar_t file[1024]=L"";
    OPENFILENAMEW of{sizeof(of)};
    of.hwndOwner=settings;of.lpstrFile=file;of.nMaxFile=1024;
    auto kinds=fileKinds({ru(L"Картинки"),L"*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.ico"});of.lpstrFilter=kinds.c_str();
    of.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;
    if(!GetOpenFileNameW(&of))return false;
    auto picture=Thumbs::load(file,96);
    if(!picture->w){warn(ru(L"Не удалось открыть эту картинку. Выберите другую."));return false;}
    Canvas c(96,96);c.begin();drawPicture(c,*picture,{0,0,96,96},true);c.end();c.save(logoPath().c_str());
    loadLogo();return logoPicture&&logoPicture->w;
}
void useSet(int set){
    if(set==prefs.dockSet)return;
    saveOrder(prefs.dockSet);prefs.dockSet=set;prefs.save();
    loadOrder(set); // a new set begins as a copy of the current one
    dockChanged();
    capsule.report(wstring(ru(L"Док: "))+setNames[set],0xe90e,0x7ad1ff,motion::now());motion::frames.request();
}
bool pinHere(Pin p,int index){
    wstring name=p.name;
    if(!addPin(move(p),index)){
        capsule.report(pins.size()>=mostPins?ru(L"В доке больше нет места"):ru(L"Уже есть в доке"),0xe718,0xffaa39,motion::now());
        motion::frames.request();return false;
    }
    dockChanged();
    capsule.report(name+ru(L" в доке"),0xe718,0x76deaa,motion::now());motion::frames.request();return true;
}
void choosePin(){
    wchar_t file[1024]=L"";
    OPENFILENAMEW of{sizeof(of)};
    of.hwndOwner=settings;of.lpstrFile=file;of.nMaxFile=1024;
    auto kinds=fileKinds({ru(L"Программы"),L"*.exe;*.lnk"});of.lpstrFilter=kinds.c_str();
    of.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY|OFN_NODEREFERENCELINKS;
    if(GetOpenFileNameW(&of))pinHere(pinFor(file),pinEnd());
}
atomic<int> binItems=-1; // counted on another thread: a full bin on a slow disk takes a while
void lookAtBin(){
    static atomic<bool> busy=false;
    if(busy.exchange(true))return;
    try{thread([]{SHQUERYRBINFO info{sizeof(info)};if(SUCCEEDED(SHQueryRecycleBinW(nullptr,&info)))binItems=info.i64NumItems>0;busy=false;}).detach();}
    catch(const system_error&){busy=false;}
}
void emptyBin(){
    if(menu::ask(nullptr,ru(L"Очистить корзину?"),ru(L"Файлы из неё удалятся навсегда, вернуть их будет нельзя."),{ru(L"Очистить"),ru(L"Отмена")},0xe74d,true)!=1)return;
    HRESULT result=SHEmptyRecycleBinW(nullptr,nullptr,SHERB_NOCONFIRMATION);sound(chime::Trash);
    if(FAILED(result)&&result!=E_UNEXPECTED)warn(ru(L"Корзину не удалось очистить полностью.")); // E_UNEXPECTED: it was already empty
    lookAtBin();
}
// Files dropped on the dock: a program is pinned, other files open in the program under the pointer.
void dropFiles(HDROP drop){
    POINT p{};DragQueryPoint(drop,&p);
    vector<wstring> files;
    for(UINT i=0,n=min(DragQueryFileW(drop,~0u,nullptr,0),200u);i<n;i++){
        wstring path(DragQueryFileW(drop,i,nullptr,0)+1,0);
        path.resize(DragQueryFileW(drop,i,path.data(),UINT(path.size())));files.push_back(path);
    }
    DragFinish(drop);
    int j=layout.hit(float(p.x),float(p.y)),id=j<0?-1:order[j];
    if(files.empty())return;
    if(id==Bin){
        wstring list;for(auto& f:files)list+=f+wstring(1,L'\0');
        list+=L'\0';
        SHFILEOPSTRUCTW op{};op.hwnd=menuOwner;op.wFunc=FO_DELETE;op.pFrom=list.c_str();
        op.fFlags=FOF_ALLOWUNDO|FOF_WANTNUKEWARNING; // Windows asks before anything that cannot be undone
        SHFileOperationW(&op);lookAtBin();return;
    }
    vector<wstring> documents;int place=j<0?pinEnd():min(j,pinEnd());
    for(auto& f:files)if(hasEnding(f,L".exe")||hasEnding(f,L".lnk"))pinHere(pinFor(f),place);else documents.push_back(f);
    if(documents.empty())return;
    wstring program=id>=Count?pins[id-Count].exe:id==Web?browserPath():id==Editor?L"notepad.exe":id==Paint?L"mspaint.exe":L"";
    if(program.empty()){
        capsule.report(ru(L"Бросьте файл на значок программы"),0xe8e5,0xffaa39,motion::now());motion::frames.request();return;
    }
    for(size_t i=0;i<documents.size()&&i<20;i++)
        ShellExecuteW(nullptr,L"open",program.c_str(),(L"\""+documents[i]+L"\"").c_str(),nullptr,SW_SHOWNORMAL);
    layout.jump(j,motion::now());moveDock();
}
void turnWindows(int id,int delta){
    static int rest=0;rest+=delta;
    int steps=rest/WHEEL_DELTA;rest%=WHEEL_DELTA;
    if(!steps||id<0)return;
    auto list=itemWindows[id];
    erase_if(list,[](HWND w){return !IsWindow(w)||!IsWindowVisible(w);});
    if(list.empty())return;
    sort(list.begin(),list.end()); // the front one changes with every step, this order does not
    auto now=find(list.begin(),list.end(),GetForegroundWindow());
    int n=int(list.size()),i=now==list.end()?0:((int(now-list.begin())-steps)%n+n)%n;
    if(IsIconic(list[i]))ShowWindowAsync(list[i],SW_RESTORE);
    SetForegroundWindow(list[i]);
}
void say(const wchar_t* text,wchar_t glyph,Color tone=0x76deaa){capsule.report(text,glyph,tone,motion::now());motion::frames.request();}
void bringForward(HWND w){if(IsIconic(w))ShowWindowAsync(w,SW_RESTORE);takeFocus(w);}
void showWindows(){
    if(deck.open){deck.hide();return;}
    if(full||showingClock||arranging||menuOpen||greeting)return;
    closeQuick(true);closeLauncher(true);closePeek();hideTip(true);hideVolume();
    deck.choose=bringForward;
    if(deck.show(openWindows(),false,scale,sw,sh,motion::options.desktop))takeFocus(deck.w);
}
// Alt with the key above Tab. The panel stays while Alt is held.
void switchWindows(bool back){
    if(deck.open&&deck.strip){deck.step(back?-1:1);return;}
    if(deck.open)return;
    auto list=openWindows();deck.choose=bringForward;
    HWND front=GetForegroundWindow();bool here=!list.empty()&&list[0]==front;
    if(!deck.show(list,true,scale,sw,sh,false))return;
    if(back)deck.step(-1);else if(here&&list.size()>1)deck.step(1);
    SetTimer(dock,14,15,nullptr);
}
bool windowCommand(int cmd,HWND w){
    if(cmd<500||cmd>526)return false;
    bool good=IsWindow(w)&&w!=GetShellWindow()&&programWindow(w);
    if(cmd<500+ZoneCount){
        if(!good||!places.put(w,Zone(cmd-500)))say(ru(L"Это окно передвинуть нельзя"),0xe7ba,0xffd76a);
    }else if(cmd==520){
        bool on=good&&!Places::onTop(w);
        if(!good||!places.lift(w,on))say(ru(L"С этим окном так нельзя"),0xe7ba,0xffd76a);
        else say(on?ru(L"Окно поверх всех"):ru(L"Окно как обычно"),0xe840);
    }else if(cmd==521){flip(DimOthers);say(prefs.on[DimOthers]?ru(L"Остальные окна темнее"):ru(L"Без затемнения"),0xe793);}
    else if(cmd==522)showWindows();
    else if(cmd==524){
        HMENU h=CreatePopupMenu();Zone now=good?places.zoneOf(w):NoZone;
        static const wchar_t* keys[]={L"",L"\tCtrl+Alt+←",L"\tCtrl+Alt+→",L"",L"\tCtrl+Alt+↓",L"",L"",L"",L"",L"\tCtrl+Alt+↑",L""};
        for(Zone z:{LeftHalf,RightHalf,TopHalf,BottomHalf,NoZone,TopLeft,TopRight,BottomLeft,BottomRight,NoZone,Whole,Middle}){
            if(z==NoZone)separator(h);
            else menu::add(h,500+z,(wstring(zoneNames[z])+(prefs.on[WindowKeys]?keys[z]:L"")).c_str(),z==Whole?0xe922:z==Middle?0xe73f:0xe7c4,now==z?MF_CHECKED:0);
        }
        POINT p{};screen::pointer(&p);menuOpen=true;int zone=menu::track(h,p.x,p.y);menuOpen=false;DestroyMenu(h);
        if(zone)windowCommand(zone,w);
    }else if(cmd==525){int n=Places::keep(openWindows());say(n<0?ru(L"Запомнить не удалось"):(ru(L"Запомнено окон: ")+to_wstring(n)).c_str(),0xe74e);}
    else if(cmd==526){int n=Places::back(openWindows());say(n<0?ru(L"Сначала запомните расстановку"):(ru(L"Вернулось окон: ")+to_wstring(n)).c_str(),0xe7a7);}
    return true;
}
void cornerAction(int action){
    switch(action){
    case CornerWindows:showWindows();break;
    case CornerDesktop:toggleDesktop();break;
    case CornerMenu:showLauncher();break;
    case CornerLock:LockWorkStation();break;
    case CornerClock:clockMode(true);break;
    case CornerCentre:showQuick(false);break;
    }
}
void watchCorners(){
    POINT p{};
    if(!screen::pointer(&p)||full||showingClock)return;
    if(p.x<0||p.y<0||p.x>=sw||p.y>=sh)p={sw/2,sh/2}; // on another monitor
    bool busy=arranging||menuOpen||menu::Modal::open||(GetAsyncKeyState(VK_LBUTTON)&0x8000)||(GetAsyncKeyState(VK_RBUTTON)&0x8000);
    int at=corners.look(p,sw,sh,busy,motion::now());
    if(at>=0)cornerAction(prefs.corner[at]);
}
// Shortcuts that Windows itself delivers. They are given back while a full-screen program is in front.
struct HotKey {int id;UINT mods,vk;Flag flag;};
constexpr HotKey hotKeys[]={{3,MOD_CONTROL|MOD_ALT,VK_LEFT,WindowKeys},{4,MOD_CONTROL|MOD_ALT,VK_RIGHT,WindowKeys},{5,MOD_CONTROL|MOD_ALT,VK_UP,WindowKeys},
    {6,MOD_CONTROL|MOD_ALT,VK_DOWN,WindowKeys},{7,MOD_CONTROL|MOD_ALT,VK_SPACE,WindowKeys},{8,MOD_ALT,VK_OEM_3,SwitchKey},{9,MOD_ALT|MOD_SHIFT,VK_OEM_3,SwitchKey}};
void syncWin(){if(!screen::second)winKey.sync(prefs.startMenu,dock,WM_APP+38);}
void syncKeys(){
    if(screen::second)return; // the keys belong to the main process
    static bool held[size(hotKeys)]{};
    for(size_t i=0;i<size(hotKeys);i++){
        bool want=prefs.on[hotKeys[i].flag]&&!full&&!showingClock&&!arranging;
        if(want==held[i])continue;
        held[i]=want;
        if(want)RegisterHotKey(dock,hotKeys[i].id,hotKeys[i].mods|MOD_NOREPEAT,hotKeys[i].vk);else UnregisterHotKey(dock,hotKeys[i].id);
    }
}
void hotKey(int id){
    HWND front=GetForegroundWindow();
    if(id>=3&&id<=6){
        if(!programWindow(front))return;
        static const int keys[]={VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN};
        windowCommand(500+nextZone(places.zoneOf(front),keys[id-3]),front);
    }else if(id==7)showWindows();
    else if(id==8||id==9)switchWindows(id==9);
}
void dropdown(int kind);
// The right button on an icon of the dock.
void itemMenu(int j){
    if(menu::Modal::open||j<0||j>=int(order.size())||arranging)return;
    int id=order[j];
    closePeek();hideTip();
    HMENU h=CreatePopupMenu();
    vector<HWND> open=id>=0?itemWindows[id]:vector<HWND>{};
    erase_if(open,[](HWND w){return !IsWindow(w)||!IsWindowVisible(w);});
    if(id<0)menu::add(h,1,ru(L"Убрать разделитель"),0xe711);
    else{
        for(int i=0;i<int(open.size())&&i<8;i++){
            wchar_t title[64]{};GetWindowTextW(open[i],title,60);
            for(auto& ch:title)if(ch==L'\t')ch=L' ';
            menu::add(h,100+i,title,0xe737,open[i]==previousActive?MF_CHECKED:0);
        }
        if(!open.empty())separator(h);
        menu::add(h,2,open.empty()?ru(L"Открыть"):ru(L"Открыть ещё одно окно"),0xe8a7);
        if(!open.empty())menu::add(h,3,open.size()>1?ru(L"Закрыть все окна"):ru(L"Закрыть окно"),0xe8bb);
        if(id==Bin)menu::add(h,4,ru(L"Очистить корзину…"),0xe74d,binItems==0?MF_GRAYED:0);
        if(id==Files||id==Downloads)menu::add(h,5,ru(L"Открывать в Проводнике"),0xec50,prefs.on[UseExplorer]?MF_CHECKED:0);
        if(j<leftEnd())menu::add(h,1,guests.count(id)?ru(L"Закрепить в доке"):ru(L"Убрать из дока"),guests.count(id)?0xe718:0xe77a);
    }
    if(prefs.on[DockGroups]&&j<leftEnd()&&id>=0)menu::add(h,6,prefs.side?ru(L"Добавить черту сверху"):ru(L"Добавить черту слева"),0xe784,
        count(order.begin(),order.end(),int(Divider))>=mostGroups?MF_GRAYED:0);
    if(prefs.on[DockSets]){separator(h);for(int i=0;i<3;i++)menu::add(h,10+i,(wstring(ru(L"Набор: "))+setNames[i]).c_str(),0xe90e,prefs.dockSet==i?MF_CHECKED:0);}
    separator(h);menu::add(h,7,ru(L"Настройки дока…"),0xe713);menu::add(h,8,ru(L"Вид…"),0xe7b3);
    auto b=layout.hits[j];
    POINT p{lround(layout.x+b.x+b.w/2-90*scale),lround(layout.y+b.y-6*scale)};
    if(prefs.side)p={lround(prefs.side==1?layout.x+b.x-280*scale:layout.x+b.x+b.w+8*scale),lround(layout.y+b.y)};
    menuOpen=true;
    int cmd=menu::track(h,p.x,p.y,!prefs.side);
    menuOpen=false;DestroyMenu(h);
    if(cmd==1&&guests.erase(id)){
        erase(order,id);order.insert(order.begin()+pinEnd(),id);dockChanged();
    }else if(cmd==1){removeItem(j);dockChanged();}
    else if(cmd==2)startItem(id);
    else if(cmd==3)for(auto w:open)PostMessageW(w,WM_CLOSE,0,0);
    else if(cmd==4)emptyBin();
    else if(cmd==5){prefs.on[UseExplorer]=!prefs.on[UseExplorer];prefs.save();previousActive=nullptr;updateWindows();redraw();}
    else if(cmd==6){order.insert(order.begin()+j,Divider);dockChanged();}
    else if(cmd==7)showSpace(DockPage);
    else if(cmd==8)dropdown(-1);
    else if(cmd>=10&&cmd<13)useSet(cmd-10);
    else if(cmd>=100&&cmd-100<int(open.size())){
        if(IsIconic(open[cmd-100]))ShowWindowAsync(open[cmd-100],SW_RESTORE);
        SetForegroundWindow(open[cmd-100]);
    }
}
// One of the switches from the table of flags.
// The dark theme from sunset to sunrise. The theme chosen by hand in between is left alone.
void evening(bool now){
    static int was=-1;if(!prefs.on[EveningDark]){was=-1;return;}
    int rise=420,set=1200,m=today.wHour*60+today.wMinute;sunToday(rise,set);
    int night=m<rise||m>=set;if(night==was&&!now)return;
    was=night;if(prefs.dark!=bool(night))invoke(27);
}
// Our window beside the taskbar listens only while the arrow is in the bar.
void syncTray(){
#ifndef LOCAL_TEST
    traybox::sync(prefs.on[BarTray]&&prefs.panel&&!screen::second,dock,WM_APP+50);
#endif
}
void flip(Flag f){
    bool on=prefs.on[f]=!prefs.on[f];
    if(f==DockSets&&!on&&prefs.dockSet){prefs.on[f]=true;useSet(0);prefs.on[f]=false;}
    prefs.save();
    if(f==DockGroups&&!on&&erase(order,int(Divider)))dockChanged();
    if(f==DockBadges&&!on)badges.fill(0);
    if(f==UseExplorer)previousActive=nullptr;
    if(f==BarTray)syncTray();
    if(f==AllScreens&&!screen::second)copies.sync(on);
    if(f==MoneyNet)rates::update(dock);
    if(f==WindowKeys||f==SwitchKey)syncKeys();
    if(on&&(f==WeatherWall||f==DailyWall))prefs.on[f==WeatherWall?DailyWall:WeatherWall]=false,prefs.save();
    if(f==LiveWall)liveWall(); // stops the timer first, so that no flakes stay on the picture
    if(f==WeatherWall||f==DailyWall||f==LiveWall||f==MovingWall||f==WallAccent)setWallpaper();
    if(f==EveningDark)evening(true);
    if(f==UiSounds)sound(chime::Notice);
    if(f==StackCards){fillPlan();updateWindows();paintWidgets(false,true);}
    capsule.changed=true;motion::frames.request();
    paintDock();updateWindows();redraw();
}
// Lets the user choose files and copies them into the gallery. Returns the name of the first new one.
wstring addWalls(bool films){
    vector<wchar_t> buf(32768);
    OPENFILENAMEW of{sizeof(of)};
    of.hwndOwner=settings;of.lpstrFile=buf.data();of.nMaxFile=DWORD(buf.size());
    wstring kinds=films?fileKinds({ru(L"Картинки, GIF и видео"),L"*.jpg;*.jpeg;*.png;*.bmp;*.webp;*.heic;*.tif;*.tiff;*.jxr;*.gif;*.mp4;*.m4v;*.mov;*.webm;*.mkv;*.wmv;*.avi"}):
        fileKinds({ru(L"Картинки"),L"*.jpg;*.jpeg;*.png;*.bmp;*.webp;*.heic;*.tif;*.tiff;*.jxr"});of.lpstrFilter=kinds.c_str();
    of.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY|(films?OFN_ALLOWMULTISELECT:0);
    if(!GetOpenFileNameW(&of))return L"";
    // One file comes as a full path, several as a folder followed by names.
    vector<wstring> files;for(auto p=buf.data();*p;p+=wcslen(p)+1)files.push_back(p);
    if(files.size()>1){auto dir=files[0];files.erase(files.begin());for(auto& f:files)f=joined(dir,f);}
    wstring first;const wchar_t* why=nullptr;walls::refresh();SetCursor(LoadCursorW(nullptr,IDC_WAIT));
    for(auto& f:files){
        const wchar_t* bad=nullptr;auto name=walls::add(f,bad);if(name.empty()){why=bad;continue;}
        if(first.empty())first=name;
    }
    walls::refresh();if(why)warn(why);
    return first;
}
// scene: a place in "landscapes"; the last one is the user's own picture of this name.
void useWall(int scene,const wstring& name=L""){
    if(scene==3){Canvas::ownName=name;Canvas::ownEdition++;}
    prefs.backdrop=scene;prefs.wall=true;prefs.on[WeatherWall]=prefs.on[DailyWall]=false;
    prefs.save();setWallpaper(true);redraw();
}
void dropWall(const wstring& name){
    if(menu::ask(settings,ru(L"Убрать эти обои?"),ru(L"Удалится копия в папке MacDesktop. Ваш исходный файл останется."),{ru(L"Убрать"),ru(L"Отмена")},0xe74d)!=1)return;
    if(Canvas::ownName==name){
        walls::player.halt();Canvas::ownName.clear();Canvas::ownEdition++;if(prefs.backdrop==3)prefs.backdrop=0;setWallpaper();
    }
    if(Canvas::artName==name){Canvas::artName.clear();Canvas::ownEdition++;if(prefs.art==4)prefs.art=0;paintWidgets(true);}
    prefs.save();walls::remove(name);walls::refresh();redraw();
}
// The capsule and its panel show the weather even while the widgets are hidden.
bool weatherShown(){return prefs.widgets||prefs.capsule!=2||prefs.on[WeatherWall]||prefs.on[LiveWall];}
bool songWanted(){return prefs.capsule!=2||(prefs.widgets&&prefs.widgetOn[PlayerW]);}
void watchSong(){
    if(songWanted())transport::start(dock);
    else{transport::stop();capsule.setTrack({});KillTimer(dock,7);}
}
// A chosen note is known by its title.
// shortcut: a renamed note is lost and the newest one is shown again, give notes a number of their own if it matters
unsigned titleKey(const wstring& s){unsigned n=2166136261u;for(wchar_t c:s)n=(n^c)*16777619u;return max(1u,n&0x7fffffff);}
int cardNote(const notes::Book& book){
    int last=-1;
    for(int i=0;i<int(book.items.size());i++){
        auto& e=book.items[i];if(e.trash)continue;
        if(prefs.note&&titleKey(e.heading())==prefs.note)return i;
        if(last<0||e.changed>book.items[last].changed)last=i;
    }
    return last;
}
// The note for the widget, read again only after the file has changed.
FILETIME noteSeen{};
bool readNote(){
    auto& seen=noteSeen;WIN32_FILE_ATTRIBUTE_DATA file{};
    GetFileAttributesExW(notes::Book::path().c_str(),GetFileExInfoStandard,&file);
    if(!CompareFileTime(&seen,&file.ftLastWriteTime))return false;
    notes::Book book;if(!book.load())return false; // busy or damaged: keep what is shown
    seen=file.ftLastWriteTime;
    const int n=cardNote(book);auto last=n<0?nullptr:&book.items[n];
    gadgets.noteTitle=last?last->heading():L"";gadgets.noteText=last?last->body.substr(0,500):L"";
    return true;
}
// What the widgets show changes slowly, so most of it is collected once a minute.
void feedCards(){
    if(!prefs.widgets)return;
    gadgets.song=&capsule.song;
    if(prefs.widgetOn[DiskW])gadgets.readDisks();
    if(prefs.widgetOn[NoteW])readNote();
    rates::update(dock);
}
void refreshCards(){
    if(!prefs.widgets||full||showingClock)return;
    static int turn=0;turn++;
    if(prefs.widgetOn[LoadW]&&turn%5==0){
        load.take(motion::now());gpuLoad.sample();
        static int shown=-1;int now=load.cpu*10000+load.ram*100+gpuLoad.value;
        if(now!=shown){shown=now;gadgets.gpu=gpuLoad.value;paintCard(LoadW);}
    }
    if(static bool ticking=false;prefs.widgetOn[ClockW]&&handClock()&&!ticking){ticking=true;SetTimer(dock,20,20,nullptr);}
    else if(ticking&&!(prefs.widgetOn[ClockW]&&handClock())){ticking=false;KillTimer(dock,20);}
    if(prefs.widgetOn[PlayerW]&&capsule.song.playing&&turn%3==0)paintCard(PlayerW);
    if(prefs.widgetOn[NoteW]&&turn%5==2&&readNote())paintCard(NoteW);
}
void planned(){ // the lists have changed
    if(!planner.save())warn(ru(L"Не удалось сохранить дела и события."));
    paintCard(TodoW);paintCard(CountdownW);
}
void addTodo(){
    wstring text;
    if(menu::prompt(nullptr,ru(L"Новое дело"),ru(L"Напишите, что нужно сделать."),text)){planner.todos.push_back({text});planned();}
}
void chooseWait(){
    wstring text,name;Moment when,now=Moment::of(today);
    if(!menu::prompt(nullptr,ru(L"До какого дня считать?"),ru(L"Например: 25.05 День рождения или 01.09.2027 Отпуск"),text))return;
    if(!readWhen(text,now,when,name)){warn(ru(L"Не вижу даты. Напишите её так: 25.05 День рождения."));return;}
    // Without a year the day comes back every year.
    int a,b,c;bool year=false;
    for(size_t i=0;i<text.size()&&!year;i++)year=swscanf(text.c_str()+i,L"%d%*l[./年]%d%*l[./月]%d",&a,&b,&c)==3;
    planner.wait={year?when.year:0,when.month,when.day};planner.waitName=name.empty()?ru(L"Осталось"):name;planned();
}
void cardClick(int i,float x,float y){
    switch(i){
    case MonthW:launchItem(Calendar);break;
    case WeatherW:case HoursW:case SunW:showSpace(WeatherPage);break;
    case ArtW:prefs.art=(prefs.art+1)%artCount();prefs.save();paintWidgets(true);break;
    case NoteW:{
        if(screen::second){openNote(-1);break;}
        bool fresh=!notes::window.w;notes::window.show();
        auto& book=notes::window.book;
        if(fresh&&notes::window.w&&!book.items.empty()){
            int last=cardNote(book);
            if(last>=0){book.current=last;notes::window.sync();}
        }
        break;}
    case TodoW:{
        int id=gadgets.hit(i,x,y);
        if(id==Gadgets::AddTodo||(id<0&&planner.todos.empty()))addTodo();
        else if(id>=0&&id<int(planner.todos.size())){planner.todos[id].done=!planner.todos[id].done;planned();}
        break;}
    case BatteryW:openPath(L"ms-settings:batterysaver");break;
    case LoadW:launchItem(Tasks);break;
    case DiskW:launchItem(Files);break;
    case CountdownW:chooseWait();break;
    case WorldW:showQuick(false,Quick::Month);break;
    case PlayerW:if(int id=gadgets.hit(i,x,y);id>0)transport::request(id,capsule.song);break;
    case MoneyW:rates::asked=0;rates::update(dock);paintCard(MoneyW);break;
    }
}
// After a widget grew or came to a new place: if it lies on another one, it moves to the nearest free place.
void settleWidget(int i){
    plan.changed=false;fillPlan();vector<Box> taken;
    for(int j=0;j<WidgetKinds;j++)if(j!=i&&widgetShown(j))taken.push_back(cardBox(j,plan.x[j],plan.y[j]));
    POINT p{plan.x[i],plan.y[i]};if(!freeSpot(i,p,taken)||(p.x==plan.x[i]&&p.y==plan.y[i]))return;
    plan.x[i]=p.x;plan.y[i]=p.y;savePlan();
}
// Another widget takes the place and the size of this one.
void replaceWidget(int i,int by){
    const auto spot=widgetSpot(i);const bool stacked=inStack(i);
    prefs.widgetOn[i]=false;prefs.widgetOn[by]=true;prefs.widgetSize[by]=prefs.widgetSize[i];prefs.stack&=~(1<<by);
    if(stacked){prefs.stack=(prefs.stack&~(1<<i))|1<<by;prefs.stackTop=by;}
    placeX(by)=clamp(MulDiv(spot.x,10000,travelX(by)),0,10000);placeY(by)=clamp(MulDiv(spot.y-minY(),10000,travelY(by)),0,10000);
    prefs.save();settleWidget(by);
}
void chooseZone(int place,bool calendar=true);
// Which note the widget shows.
void noteMenu(){
    notes::Book saved;if(!notes::window.w&&!saved.load())return;
    auto& book=notes::window.w?notes::window.book:saved;vector<int> all;
    for(int i=0;i<int(book.items.size());i++)if(!book.items[i].trash)all.push_back(i);
    sort(all.begin(),all.end(),[&](int a,int b){return book.items[a].changed>book.items[b].changed;});if(all.size()>20)all.resize(20);
    HMENU h=CreatePopupMenu();menu::add(h,1,ru(L"Самая новая"),0xe823,prefs.note?0:MF_CHECKED);AppendMenuW(h,MF_SEPARATOR,0,nullptr);
    vector<unsigned> keys;
    for(int i:all){auto name=book.items[i].heading();if(name.size()>40)name=name.substr(0,39)+L"…";keys.push_back(titleKey(book.items[i].heading()));
        menu::add(h,1+int(keys.size()),name.c_str(),0xe8a5,prefs.note==keys.back()?MF_CHECKED:0);}
    POINT p{};screen::pointer(&p);menuOpen=true;int cmd=menu::track(h,p.x,p.y);menuOpen=false;DestroyMenu(h);
    if(cmd>0){prefs.note=cmd==1?0:keys[cmd-2];noteSeen={};}
}
// From which currencies the widget counts, or into which one.
void moneyMenu(bool to){
    HMENU h=CreatePopupMenu();const auto now=rates::chosen();const string goal=rates::target(),own=rates::home();
    if(to){menu::add(h,1,(ru(L"По региону: ")+wstring(own.begin(),own.end())).c_str(),0xe774,prefs.moneyTo?0:MF_CHECKED);AppendMenuW(h,MF_SEPARATOR,0,nullptr);}
    for(int j=0;j<int(size(moneyCodes));j++){
        const bool on=to?prefs.moneyTo==j+1:find(now.begin(),now.end(),j)!=now.end();
        menu::add(h,2+j,wstring(moneyCodes[j],moneyCodes[j]+3).c_str(),0xe8c7,on?MF_CHECKED:!to&&moneyCodes[j]==goal?MF_GRAYED:0);
    }
    POINT p{};screen::pointer(&p);menuOpen=true;const int cmd=menu::track(h,p.x,p.y);menuOpen=false;DestroyMenu(h);
    if(cmd<1)return;
    if(!to)return rates::choose(cmd-2);
    // The old goal takes the place of the new one in the list, so that no line is lost.
    const auto old=find(begin(moneyCodes),end(moneyCodes),goal)-begin(moneyCodes);
    const bool listed=cmd>1&&find(now.begin(),now.end(),cmd-2)!=now.end();
    if(listed&&old<int(size(moneyCodes))){int bits=0;for(int j:now)bits|=1<<(j==cmd-2?int(old):j);prefs.money=bits;}
    prefs.moneyTo=cmd-1;
}
void switchOwn(unsigned key,int kind);
void cardMenu(int i){
    static const wchar_t* sizes[]={ru(L"Маленький"),ru(L"Обычный"),ru(L"Большой"),ru(L"Огромный")};
    HMENU h=CreatePopupMenu();auto line=[&]{AppendMenuW(h,MF_SEPARATOR,0,nullptr);};
    if(i==TodoW){
        menu::add(h,1,ru(L"Добавить дело…"),0xe710);
        menu::add(h,2,ru(L"Убрать сделанные"),0xe74d,planner.left()==int(planner.todos.size())?MF_GRAYED:0);line();
    }
    if(i==CountdownW){menu::add(h,3,ru(L"Выбрать день…"),0xe787);line();}
    if(i==WeatherW||i==HoursW||i==SunW){menu::add(h,7,ru(L"Выбрать город…"),0xe707);line();}
    if(i==NoteW){menu::add(h,6,ru(L"Выбрать заметку…"),0xe8a5);line();}
    if(i==ClockW){for(int j=0;j<int(size(clockFaces));j++)menu::add(h,50+j,clockFaces[j],0xe917,prefs.clockFace==j?MF_CHECKED:0);line();}
    if(i==ArtW){
        const wchar_t* arts[]={ru(L"Волны"),ru(L"Озеро"),ru(L"Альпы"),ru(L"Дюны"),ru(L"Своя картинка")};
        for(int j=0;j<artCount();j++)menu::add(h,40+j,arts[j],0xeb9f,prefs.art==j?MF_CHECKED:0);
        menu::add(h,45,ru(L"Выбрать картинку…"),0xe710);line();
    }
    if(i==DiskW){for(auto& d:Gadgets::drives())menu::add(h,60+((d[0]|32)-L'a'),d.substr(0,2).c_str(),0xeda2,Gadgets::wantsDisk(d.c_str())?MF_CHECKED:0);line();}
    if(i==LoadW){for(int j=0;j<3;j++)menu::add(h,90+j,loadNames[j],0xe950,prefs.loadRows>>j&1?MF_CHECKED:0);line();}
    if(i==MoneyW){
        wstring from;for(int j:rates::chosen())from+=(from.empty()?L"":L", ")+wstring(moneyCodes[j],moneyCodes[j]+3);
        const string to=rates::target();
        menu::add(h,100,(ru(L"Из валюты: ")+from+L"…").c_str(),0xe8c7);menu::add(h,101,(ru(L"В валюту: ")+wstring(to.begin(),to.end())+L"…").c_str(),0xe8ab);line();
    }
    if(i==WorldW){for(int j=0;j<min(3,prefs.zones()+1);j++)menu::add(h,120+j,prefs.zone[j]<0?ru(L"Добавить город…"):zones::cities[prefs.zone[j]].name,0xe909);line();}
    for(int j=0;j<4;j++)menu::add(h,10+j,sizes[j],0xe740,prefs.widgetSize[i]==j?MF_CHECKED:0);
    line();
    if(prefs.on[StackCards]&&prefs.widgetOn[i])menu::add(h,130,inStack(i)?ru(L"Убрать из стопки"):ru(L"Положить в стопку"),0xe81e);
    menu::add(h,8,ru(L"Заменить на…"),0xe8ab);
    menu::add(h,4,ru(L"Убрать виджет"),0xe711);
    menu::add(h,5,ru(L"Все виджеты…"),0xe713);
    if(screen::second)menu::add(h,9,ru(L"Свои виджеты на этом мониторе"),0xe7f4,prefs.own>>screen::OwnWidgets&1?MF_CHECKED:0);
    POINT p{};screen::pointer(&p);
    menuOpen=true;int cmd=menu::track(h,p.x,p.y);menuOpen=false;DestroyMenu(h);
    if(cmd==1)addTodo();
    else if(cmd==2){erase_if(planner.todos,[](auto& t){return t.done;});planned();}
    else if(cmd==3)chooseWait();
    else if(cmd==4)invoke(640+i);
    else if(cmd==5)showSpace(WidgetsPage);
    else if(cmd>=10&&cmd<14){prefs.widgetSize[i]=cmd-10;prefs.save();settleWidget(i);paintWidgets(false,true);redraw();}
    else if(cmd==7)showSpace(WeatherPage);
    else if(cmd==9)switchOwn(screen::key(),screen::OwnWidgets);
    else if(cmd==8){
        h=CreatePopupMenu();for(int j=0;j<WidgetKinds;j++)if(!prefs.widgetOn[j]&&(j!=BatteryW||batteryHere()))menu::add(h,1+j,widgetNames[j],0xe8a9);
        menuOpen=true;cmd=menu::track(h,p.x,p.y);menuOpen=false;DestroyMenu(h);
        if(cmd>0){replaceWidget(i,cmd-1);watchSong();feedCards();updateWindows();paintWidgets(false,true);redraw();}
    }else if(cmd==130){switchStack(i);if(!inStack(i))settleWidget(i);fillPlan();updateWindows();paintWidgets(false,true);redraw();}
    else if(cmd>=120)chooseZone(cmd-120,false);
    else if(cmd){
        if(cmd==6)noteMenu();
        else if(cmd==45){auto name=addWalls(false);if(name.empty())return;Canvas::artName=name;Canvas::ownEdition++;prefs.art=4;}
        else if(cmd>=100)moneyMenu(cmd==101);
        else if(cmd>=90){if(prefs.loadRows!=1<<(cmd-90))prefs.loadRows^=1<<(cmd-90);} // the last row stays
        else if(cmd>=60){
            if(!prefs.disks)for(auto& d:Gadgets::drives())prefs.disks|=1<<((d[0]|32)-L'a');
            prefs.disks^=1<<(cmd-60);
        }else if(cmd>=50)prefs.clockFace=cmd-50;
        else if(cmd>=40)prefs.art=cmd-40;
        prefs.save();feedCards();paintCard(i,i==ArtW);redraw();
    }
}
void startWeather(){
    if(screen::second||!weatherShown())return;
    if(meteo::here||(meteo::city.empty()&&!prefs.asked))meteo::locate(dock);
    meteo::update(dock);
}
void askCity(){
    meteo::asking=true;askLater=full||showingClock||locked||greeting;
    if(askLater)return;
    prefs.asked=true;prefs.save();
    showSpace(WeatherPage);spaceUI.focus=24;redraw();
}
void takePlace(const meteo::Place& p,bool fromWindows){
    meteo::asking=askLater=meteo::spotWanted=false;
    meteo::forget();meteo::change(p,fromWindows,dock);
    spaceUI.location=p.name;spaceUI.focus=-1;
    if(!prefs.asked){prefs.asked=true;prefs.save();}
    paintWidgets();redraw();
}
void located(bool ok){
    meteo::locating=false;redraw();
    if(!exchange(meteo::spotWanted,false)){paintWidgets();return;}
    if(!ok){if(!meteo::here)askCity();paintWidgets();return;}
    meteo::Place p;{lock_guard guard(meteo::weatherLock);p=meteo::spotPending;}
    if(meteo::here&&abs(p.lat-meteo::cityLat)<.03&&abs(p.lon-meteo::cityLon)<.03){paintWidgets();return;}
    takePlace(p,true);
    capsule.report(ru(L"Погода для вашего места"),0xe707,0x7ad1ff,motion::now());motion::frames.request();
}
void fileMenu();
bool toolCommand(int id);
void invoke(int id,bool dbl){
    auto& u=spaceUI;
    u.focus=id==23||id==24||(id==25&&u.renaming.made.empty())?id:-1;
    if(u.page==Manager&&(id==48||(id>=901&&id<=904&&id!=903))){if(id==48)fileMenu();else toolCommand(id);return;}
    if(u.focus==23)u.chosen=-1;
    if(id>=100&&id<100+AlbumsPage){changePage(Page(id-100));return;}
    if(id>=600&&id<600+FlagCount&&u.page!=Manager&&u.page!=AlbumsPage){flip(Flag(id-600));return;}
    if(id==173){prefs.resetTiles();prefs.save();capsule.report(ru(L"Плитки на своих местах"),0xe73e,0x76deaa,motion::now());motion::frames.request();return;}
    if(id>=174&&id<=179){
        // A second click on the own picture chooses another one.
        if(id==179&&(prefs.logo==5||!logoPicture)&&!chooseLogo())return;
        prefs.logo=id-174;apply();return;
    }
    if(id>=820&&id<820+int(size(looks))){
        auto& t=looks[id-820];
        prefs.dark=t.dark;prefs.glass=t.glass;prefs.bar=t.bar;prefs.accent=t.accent;prefs.backdrop=t.backdrop;prefs.wall=true;
        prefs.on[WeatherWall]=prefs.on[DailyWall]=prefs.on[WallAccent]=false;
        apply();theme();setWallpaper(true);workDirty=true;return;
    }
    if(id==825||id==826){id==825?keepSettings():returnSettings();return;}
    if(id==168){
        HMENU h=CreatePopupMenu();for(int l:langOrder)menu::add(h,1+l,langNames[l],0,language()==l?MF_CHECKED:0);
        POINT p{};screen::pointer(&p);int cmd=menu::track(h,p.x,p.y);DestroyMenu(h);
        if(cmd&&cmd-1!=language()){if(setLanguage(cmd-1)){if(screen::second)screen::tell(screen::Restart);else reopen=true;}else warn(ru(L"Настройки не удалось сохранить."));}
        return;
    }
    if(id==827){CreateDirectoryW(chime::folder().c_str(),nullptr);openPath(chime::folder());return;}
    if(id==195){choosePin();return;}
    if(id>=196&&id<=198){useSet(id-196);return;}
    if(id==199){
        if(menu::ask(settings,ru(L"Вернуть обычные значки?"),ru(L"Закреплённые программы и разделители исчезнут из этого набора."),
            {ru(L"Вернуть"),ru(L"Отмена")},0xe777)==1){freshOrder();dockChanged();}
        return;
    }
    if(id==163){prefs.solo=!prefs.solo;prefs.save();capsule.changed=true;updateWindows();redraw();return;}
    if(id==164){prefs.islandFull=!prefs.islandFull;prefs.save();capsule.changed=true;updateWindows();redraw();return;}
    if(id==165){prefs.satellite=!prefs.satellite;prefs.save();capsule.changed=true;motion::frames.request();redraw();return;}
    if(id==146){openTimer();return;}
    if(id==183){savePlan();paintWidgets(false,true);redraw();return;}
    if(id==184){fillPlan();redraw();return;}
    if(id==185){startArrange();return;}
    if(id==186){fillPlan(true);redraw();return;}
    if(id>=640&&id<640+WidgetKinds&&u.page!=Manager&&u.page!=AlbumsPage){
        prefs.widgetOn[id-640]=!prefs.widgetOn[id-640];
        if(id-640==PlayerW)watchSong();
        feedCards();apply();return;
    }
    if(id>=660&&id<660+WidgetKinds&&u.page==WidgetsPage)return;
    if(id==147){prefs.bar=(prefs.bar+1)%4;prefs.panel=true;apply();return;}
    if(id>=150&&id<=153){prefs.bar=id-150;prefs.panel=true;apply();return;}
    if(id==160){prefs.wall=!prefs.wall;prefs.save();setWallpaper(true);redraw();return;}
    if(id==148){
        prefs.resetPosition();
        prefs.widgetX[1]=prefs.widgetX[2]=9800;
        prefs.widgetY[2]=clamp(MulDiv(int((204*widgetScale+15*scale)),10000,travelY(2)),0,10000);
        prefs.save();paintWidgets(false,true);redraw();return;
    }
    if(id>=170&&id<=172){
        prefs.capsule=id-170;prefs.save();
        watchSong();
        if(prefs.capsule==1)capsule.report(ru(L"Только при событиях"),0xe73e,0x76deaa,motion::now());
        capsule.changed=true;motion::frames.request();redraw();return;
    }
    if(id>=120&&id<=125){prefs.accent=id-120;prefs.save();redraw();return;}
    if(id==166||id==167){prefs.daylight=id==166;prefs.wall=true;prefs.save();setWallpaper(true);redraw();return;}
    if(id==161){prefs.startMenu=!prefs.startMenu;prefs.save();syncWin();redraw();return;}
    if(id==162){prefs.lockScreen=!prefs.lockScreen;prefs.save();redraw();return;}
    if(id>=50&&id<=54){if(id-50<int(meteo::found.size())){auto p=meteo::found[id-50];takePlace(p,false);}return;}
    if(u.page==Gallery&&id>=850){
        if(id<853){u.wallKind=id-850;u.resetScroll();}
        else if(id==853){if(auto name=addWalls(true);!name.empty())useWall(3,name);}
        else if(id==854){prefs.wallHidden=0;prefs.save();}
        else if(id>=Space::WallTile){
            const bool away=id>=Space::WallAway;const int n=id-(away?Space::WallAway:Space::WallTile);
            const wstring name=n>=3&&n-3<int(walls::list.size())?walls::list[n-3].name:L"";
            if(n>=3&&name.empty())return;
            if(!away)useWall(min(n,3),name);
            else if(n<3){prefs.wallHidden|=1<<n;prefs.save();}
            else dropWall(name);
        }
        redraw();return;
    }
    if(id>=840&&id<845){prefs.iconSize=Space::iconSizes[id-840];prefs.save();fitDesktop();updateWindows();redraw();return;}
    if(id==144){prefs.resetPosition();prefs.save();paintWidgets(false,true);redraw();return;}
    if(id==94)return startHello();
    if(id>=80&&id<=92){
        auto& m=motion::options;
        if(id<=82)m.speed=id-80;
        else if(id<=85)m.limit=60<<(id-83);
        else if(id==86)m.dock=!m.dock;
        else if(id==87)m.launch=!m.launch;
        else if(id==88)m.desktop=!m.desktop;
        else if(id==89)m.panels=!m.panels;
        else if(id==90)m.fold=!m.fold;
        else if(id==91)m={};
        else {replay();updateWindows();return;}
        if(capsule.song.playing)SetTimer(dock,7,m.desktop?33:900,nullptr);
        prefs.save();moveDock();updateWindows();redraw();return;
    }
    if(id>=900&&id<950&&u.page==ScreensPage){
        auto all=screen::units();const size_t n=(id-900)/screen::OwnKinds+1;
        if(n<all.size())switchOwn(all[n].key,(id-900)%screen::OwnKinds);
        return;
    }
    if(id>=800&&id<804&&u.page==ExtraPage){
        HMENU h=CreatePopupMenu();for(int i=0;i<CornerActions;i++)menu::add(h,1+i,cornerNames[i],0,prefs.corner[id-800]==i?MF_CHECKED:0);
        POINT p{};screen::pointer(&p);int cmd=menu::track(h,p.x,p.y);DestroyMenu(h);
        if(cmd){prefs.corner[id-800]=cmd-1;prefs.save();fitDesktop();updateWindows();}
        redraw();return;
    }
    if(id>=200&&id<200+Count){launchItem(id-200);return;}
    if(id>=300||(id>=41&&id<=47)||id==-1){
        if(u.page==Manager){
            auto path=u.tabs[u.tab].path;
            int tab=u.tab;bool list=u.list;
            u.folderAction(id,dbl);
            if(tab!=u.tab||path!=u.tabs[u.tab].path||list!=u.list)
                transition.start(workImage,id==42||id==44||u.tab<tab?-1:1);
        }else if(u.page==AlbumsPage){
            int album=u.albums.album,photo=u.albums.photo;
            u.albumAction(id);
            if(album!=u.albums.album||(photo<0)!=(u.albums.photo<0))transition.start(workImage,id==390||id==399?-1:1);
        }
        redraw();return;
    }
    switch(id){
    case 2:prefs.hideFull=!prefs.hideFull;break;
    case 3:if(!setStartup(startup()!=1))warn(ru(L"Автозапуск не изменён. Проверьте папку C:\\Rescue."));redraw();return;
    case 4:
        saveOrder(prefs.dockSet);{const int own=prefs.own;prefs=Pref{};prefs.own=own;}syncWin();setWallpaper();transport::start(dock);
        loadOrder();prefs.save();dockChanged();break; // the user's own programs stay in the dock
    case 5:openPath(logs);return;
    case 6:case 7:
        if(menu::ask(settings,ru(L"Имитировать сбой?"),ru(L"После трёх сбоев за пять минут программа остановится."),
            {ru(L"Проверить"),ru(L"Отмена")},0xe7ba,true)==1){
            if(id==6)ExitProcess(42);
            Sleep(INFINITE);
        }return;
    case 8:SetEvent(stopEvent);return;
    case 9:if(startup()==1&&!setStartup(false)){warn(ru(L"Не удалось отключить автозапуск."));return;}SetEvent(stopEvent);return;
    case 10:case 11:case 12:manage(id);redraw();return;
    case 25:case 26:prefs.glass=id==25;break;
    case 27:
        transition.start(workImage,0);prefs.dark=!prefs.dark;
        capsule.report(prefs.dark?ru(L"Тёмная тема"):ru(L"Светлая тема"),prefs.dark?0xe708:0xe706,0xb7afff,motion::now());break;
    case 30:case 31:case 32:prefs.side=id-30;prefs.save();fitDesktop(true);updateWindows();redraw();return;
    case 33:prefs.zoom=!prefs.zoom;break;
    case 34:prefs.panel=!prefs.panel;break;
    case 35:
        prefs.widgets=!prefs.widgets;if(prefs.widgets)startWeather();
        capsule.report(prefs.widgets?ru(L"Виджеты включены"):ru(L"Виджеты скрыты"),0xe80a,0x7ad1ff,motion::now());break;
    case 36:prefs.hideTask=!prefs.hideTask;break;
    case 37:prefs.autoHide=!prefs.autoHide;break;
    case 38:clockMode(true);return;
    case 39:takePlace({},false);return;
    case 40:if(u.location.size()>=2){KillTimer(settings,1);u.focus=24;meteo::find(u.location,true,dock);redraw();}return;
    case 48:meteo::forget();meteo::locate(dock);paintWidgets();redraw();return;
    default:redraw();return;
    }
    apply();
}
void showLauncher();
static const struct {const wchar_t* name;wchar_t glyph;const wchar_t* path;} goPlaces[]={{ru(L"Этот компьютер"),0xe7f4,L"shell:MyComputerFolder"},
    {ru(L"Рабочий стол"),0xe8fc,L"shell:Desktop"},{ru(L"Документы"),0xe8a5,L"shell:Personal"},{ru(L"Загрузки"),0xe896,L"shell:Downloads"},
    {ru(L"Изображения"),0xe8b9,L"shell:My Pictures"},{ru(L"Музыка"),0xe8d6,L"shell:My Music"},{ru(L"Видео"),0xe714,L"shell:My Video"},{ru(L"Корзина"),0xe74d,L"shell:RecycleBinFolder"}};
// The menus of the icons on the right side of the bar.
void networkMenu(HMENU h){
    wifi.read();
    for(int i=0;i<int(wifi.nets.size())&&i<12;i++){
        auto& n=wifi.nets[i];
        menu::add(h,900+i,(n.name+(n.now?ru(L"\tподключено"):n.profile.empty()?n.locked?ru(L"\tс паролем"):ru(L"\tоткрытая"):ru(L"\tизвестная"))).c_str(),
            n.signal>75?0xe701:n.signal>50?0xe874:n.signal>25?0xe873:0xe872,n.now?MF_CHECKED:0);
    }
    if(wifi.denied)menu::add(h,931,ru(L"Разрешить список сетей Wi-Fi…"),0xe707);
    else if(!wifi.present)menu::add(h,1,ru(L"Wi-Fi в компьютере нет"),0xe839,MF_GRAYED);
    else if(wifi.nets.empty())menu::add(h,1,ru(L"Сети Wi-Fi не найдены"),0xe701,MF_GRAYED);
    separator(h);menu::add(h,930,ru(L"Параметры сети…"),0xe713);
}
vector<HKL> layouts;
void languageMenu(HMENU h){
    layouts.resize(max(0,GetKeyboardLayoutList(0,nullptr)));
    layouts.resize(max(0,GetKeyboardLayoutList(int(layouts.size()),layouts.data())));
    for(int i=0;i<int(layouts.size())&&i<16;i++)
        menu::add(h,940+i,KeyWatch::language(layouts[i]).c_str(),0xe775,layouts[i]==keyWatch.layout?MF_CHECKED:0);
    separator(h);menu::add(h,959,ru(L"Параметры языка…"),0xe713);
}
void loadMenu(HMENU h){
    menu::add(h,1,(ru(L"Процессор\t")+to_wstring(load.cpu)+L" %").c_str(),0xe950,MF_GRAYED);
    menu::add(h,1,(ru(L"Память\t")+Load::gigabytes(load.ramUsed)+ru(L" из ")+Load::gigabytes(load.ramTotal)+ru(L" ГБ")).c_str(),0xe964,MF_GRAYED);
    separator(h);menu::add(h,960,ru(L"Диспетчер задач"),0xe9d9);
}
void bluetoothMenu(HMENU h){
    bluetooth.read();
    for(auto& d:bluetooth.devices)menu::add(h,970,(d.name+(d.on?ru(L"\tподключено"):L"")).c_str(),0xe702,d.on?MF_CHECKED:0);
    if(bluetooth.devices.empty())menu::add(h,1,Bluetooth::present()?ru(L"Устройств нет"):ru(L"Bluetooth в компьютере нет"),0xe702,MF_GRAYED);
    separator(h);menu::add(h,970,ru(L"Параметры Bluetooth…"),0xe713);
}
bool iconCommand(int cmd,HWND front){
    if(cmd>=1000&&cmd<1200){perform(cmd-1000);return true;}
    if(cmd>=900&&cmd<912&&cmd-900<int(wifi.nets.size())){
        auto n=wifi.nets[cmd-900];
        if(n.now)openPath(L"ms-settings:network-wifi");
        else if(!wifi.join(n))openPath(L"ms-availablenetworks:"); // Windows asks for the password itself
        else {capsule.report(ru(L"Подключаюсь: ")+n.name,0xe701,0x7ad1ff,motion::now());motion::frames.request();}
    }else if(cmd==930)openPath(L"ms-settings:network-status");
    else if(cmd==931)openPath(L"ms-settings:privacy-location");
    else if(cmd>=940&&cmd<956&&cmd-940<int(layouts.size())){
        if(IsWindow(front))PostMessageW(front,WM_INPUTLANGCHANGEREQUEST,0,LPARAM(layouts[cmd-940]));
    }else if(cmd==959)openPath(L"ms-settings:regionlanguage");
    else if(cmd==960)openPath(L"taskmgr.exe");
    else if(cmd==970)openPath(L"ms-settings:bluetooth");
    else if(cmd>=980&&cmd<980+int(size(goPlaces)))openPath(goPlaces[cmd-980].path);
    else return false;
    return true;
}
void barLight(int id,bool on){
    if(id<0)return;
    barGlow[id].aim(motion::now(),on,motion::options.desktop?120:0);barMoving=true;motion::frames.request();
}
void dropdown(int kind){
    if(menu::Modal::open)return;
    POINT pt{};if(!screen::pointer(&pt))return;
    HWND old=previousActive;
    int cmd=0;
    // Like in macOS, moving along the bar switches between the open menus.
    for(nextMenu=kind;nextMenu!=-2;){
        kind=exchange(nextMenu,-2);
        bool title=false;
        for(auto& [b,id]:barAreas)if(id==kind){pt={lround((b.x+2)*scale),lround((barHeight()+3)*scale)};title=true;break;}
        HMENU h=CreatePopupMenu();
        auto add=[&](int id,const wchar_t* name,wchar_t glyph){menu::add(h,id,name,glyph);};
        if(kind==4){
            windowMenu(h,IsWindow(old)&&Places::onTop(old));
        }else if(kind==2&&notesApp){
            add(620,ru(L"Новая заметка\tCtrl+N"),0xe70f);add(612,ru(L"Новая папка…"),0xe8f4);separator(h);
            add(626,ru(L"Экспорт…"),0xede1);add(601,ru(L"Закрыть\tCtrl+W"),0xe8bb);
        }else if(kind==12||kind==13)notes::window.fill(h,kind==13,600);
        else if(kind==2){
            add(200+Notes,ru(L"Заметки"),0xe70b);add(200+Files,ru(L"Файлы"),0xe8b7);add(200+Downloads,ru(L"Загрузки"),0xe896);
            separator(h);add(73,ru(L"Открыть Проводник"),0xec50);
        }else if(kind==10)networkMenu(h);
        else if(kind==14)languageMenu(h);
        else if(kind==15)loadMenu(h);
        else if(kind==16)bluetoothMenu(h);
        else if(kind==20){
            for(int i=0;i<int(size(goPlaces));i++){if(i==1||i==7)separator(h);add(980+i,goPlaces[i].name,goPlaces[i].glyph);}
        }
        else if(kind==3||kind==-1)viewMenu(h);
        else appMenu(h);
        if(title){barHover=-1;barLight(kind,true);}
        menuOpen=true;
        menu::away=[&,title](POINT p){
            int id=title?barHit(p.x/scale,p.y/scale):-1;
            if(id==kind||(id!=12&&id!=13&&id!=20&&(id<0||id>4)))return false;
            nextMenu=id;return true;
        };
        cmd=menu::track(h,pt.x,pt.y);
        menu::away=nullptr;menuOpen=false;DestroyMenu(h);
        if(title)barLight(kind,false);
    }
    if(cmd==Launcher::Lock+400){LockWorkStation();return;}
    if(iconCommand(cmd,old)||windowCommand(cmd,old))return;
    if(cmd>=600){
        if(notes::window.w){SetForegroundWindow(notes::window.w);notes::window.action(cmd-600);}
        return;
    }
    if(cmd>=70&&cmd<=72){
        wchar_t type[64]{};GetClassNameW(old,type,64);
        if(!IsWindow(old)||!wcscmp(type,L"WorkerW")||!wcscmp(type,L"Progman"))return;
        if(old&&old!=GetShellWindow()&&old!=dock&&old!=bar&&old!=explorerTray()){
            if(cmd==72)PostMessageW(old,WM_CLOSE,0,0);
            else ShowWindowAsync(old,cmd==70?SW_MINIMIZE:IsZoomed(old)?SW_RESTORE:SW_MAXIMIZE);
        }
    }else if(cmd==73)openPath(L"explorer.exe");
    else if(cmd==146)openTimer();
    else if(cmd==78)showSpace(WeatherPage);
    else if(cmd==79)showSpace(Protection);
    else if(cmd==93)showSpace(Animation);
    else if(cmd>=106&&cmd<100+AlbumsPage)showSpace(Page(cmd-100));
    else if(cmd==94)showLauncher();
    else if(cmd>=200)launchItem(cmd-200);
    else if(cmd)invoke(cmd);
}
void closeQuick(bool immediate){
    if(!quickLayer.wanted&&!quickLayer.dirty)return;
    if(quick.search){fileIndex.stop();vector<NoteText>().swap(noteTexts);}
    if(GetCapture()==popup)ReleaseCapture();
    if(!immediate&&quickLayer.wanted)sound(chime::Close);
    if(immediate)quickLayer.cancel();
    else {
        quickLayer.aim(false,motion::options.desktop?135:0);
        quickLayer.present(motion::now());
    }
}
void drawQuick(){
    if(!quickLayer.image)return;
    auto& c=*quickLayer.image;c.begin();
    {Transform tr(c,at(0,0,popupScale));quick.draw(c,motion::now());}
    if(c.end()){
        quickLayer.dirty=true;quickLayer.present(motion::now());
    }
}
void placeQuick(){
    popupScale=min({scale,(sw-12)/quick.w(),(sh-42*scale)/quick.h()});
    int w=ceil(quick.w()*popupScale),h=ceil(quick.h()*popupScale);
    quickLayer.set(popup,quick.search?(sw-w)/2:sw-w-int(round(barMargin(sw/scale)*scale))-3,
                   quick.search?(sh-h)/3:round((barHeight()-3)*scale),w,h);
    // Taken a little deeper: the page may grow while it is open, and then it is in the picture itself.
    if(!IsWindowVisible(popup))quickShot=prefs.glass?Shot::screen({quickLayer.x,quickLayer.y,quickLayer.x+w,quickLayer.y+h+int(240*popupScale)}):nullptr;
    lay(*quickLayer.image,quickShot,quickLayer.x,quickLayer.y);
}
void showQuick(bool search,int page){
    hideVolume();capsule.unfold(false);
    if(quickLayer.wanted&&quick.search==search&&quick.page==page){closeQuick();return;}
    bool seen=(popup&&IsWindowVisible(popup))||(startPanel&&IsWindowVisible(startPanel));closeQuick(true);closeLauncher(true);
    if(seen&&prefs.glass)DwmFlush(); // the old page must be gone from the screen before its place is looked at
    quick.search=search;quick.page=page;quick.shift=quick.filter=quick.day=0;quick.song=&capsule.song;
    if(DWORD route=0;!search)quick.online=GetBestInterface(0x08080808,&route)==NO_ERROR;
    quick.carried=-1;quick.carrying=false;
    quick.hot=-1;quick.query.clear();quick.match();
    if(search){
        auto fill=[](notes::Book& book){for(int i=0;i<int(book.items.size());i++)if(auto& e=book.items[i];!e.trash)noteTexts.push_back({e.title,e.body,i});};
        notes::Book saved;if(notes::window.w)fill(notes::window.book);else if(saved.load())fill(saved);
        fileIndex.start(spaceUI.folders,popup,WM_APP+43);rates::update(dock);
        if(launcher.apps.empty())launcher.refresh(startPanel,WM_APP+35);
    }
    if(!search&&page==Quick::Tray)quick.trayItems=traybox::shown();
    else if(!search&&page!=Quick::Month){
        quick.level=endpointLevel();quick.hasPlayer=capsule.song.active();
        quick.saver=PowerMode::saving();quick.light=brightness.level;
        if(page==Quick::Sound)mixer.load();else brightness.ask(dock,WM_APP+41);
        BOOL muted=FALSE;
        if(audioDevice.endpoint)audioDevice.endpoint->GetMute(&muted);
        quick.muted=muted;
    }
    placeQuick();
    quickLayer.dy=-14*popupScale;
    quickLayer.aim(true,motion::options.desktop?215:0);
    drawQuick();sound(chime::Open);
    SetForegroundWindow(popup);SetFocus(popup);
}
// The city of one of the three places in the calendar.
void chooseZone(int place,bool calendar){
    if(place<0||place>2)return;
    POINT p{};screen::pointer(&p);
    HMENU h=CreatePopupMenu();
    if(prefs.zone[place]>=0){menu::add(h,100,ru(L"Убрать"),0xe74d);separator(h);}
    for(int i=0;i<zones::count;i++)menu::add(h,1+i,zones::cities[i].name,0xe909,prefs.zone[place]==i?MF_CHECKED:0);
    menuOpen=true;int cmd=menu::track(h,p.x,p.y);menuOpen=false;DestroyMenu(h);
    if(cmd==100){for(int i=place;i<2;i++)prefs.zone[i]=prefs.zone[i+1];prefs.zone[2]=-1;}
    else if(cmd>0&&cmd<=zones::count)prefs.zone[place]=cmd-1;
    if(cmd){prefs.save();paintBar();paintCard(WorldW);}
    if(calendar)showQuick(false,Quick::Month);
}
void openApp(const wstring& id){
    usage.add(id);
    if(id.starts_with(L"Microsoft.WindowsCalculator_"))launchItem(Calc);
    else openPath(L"shell:AppsFolder\\"+id);
}
// Only the main process has the notes open: two of them would overwrite each other's text.
void openNote(int index){
    if(screen::second){
        if(HWND main=FindWindowW(cls,nullptr)){AllowSetForegroundWindow(ASFW_ANY);PostMessageW(main,screen::message,screen::OpenNotes,index);}
        return;
    }
    notes::window.show();
    auto& book=notes::window.book;
    if(!notes::window.w||index<0||index>=int(book.items.size()))return;
    book.group=-1;book.tag.clear();book.query.clear();book.current=index;notes::window.sync();
}
void toolWindow(int kind,const wstring& path){showSpace(Manager);spaceUI.openTool(kind,path);redraw();}
void powerAction(int id);
void copyText(const wstring& text);
void announce(const wstring& text,wchar_t glyph,Color tone){capsule.report(text,glyph,tone,motion::now());motion::frames.request();}
void shoot(bool pick){
    if(menu::Modal::open)return;
    closeQuick(true);closeLauncher(true);hideTip(true);closePeek();DwmFlush();DwmFlush();
    Shooter s;s.shot=Shot::screen({0,0,sw,sh});if(!s.shot){warn(ru(L"Не удалось снять экран."));return;}
    s.picking=pick;s.width=sw-2*Shooter::pad;s.height=sh-2*Shooter::pad;s.rise=0;
    POINT p{};screen::pointer(&p);s.pos={float(p.x),float(p.y)};
    menuOpen=true;int what=s.run(int(Shooter::pad),int(Shooter::pad));menuOpen=false;
    if(!what)return;
    if(pick){copyText(Shooter::name(s.colourAt(s.pos.x,s.pos.y)));return;}
    auto image=s.compose();if(!image){warn(ru(L"Не удалось собрать снимок."));return;}
    if(what==Shooter::Copy){
        if(copyPicture(dock,*image)){sound(chime::Shutter);announce(ru(L"Снимок скопирован"),0xe722,0x76deaa);}else warn(ru(L"Буфер обмена занят другой программой."));
    }else if(what==Shooter::Save){
        auto path=freshFile(FOLDERID_Screenshots,ru(L"Снимок"),L".png");
        if(!path.empty()&&image->save(path.c_str())){sound(chime::Shutter);announce(ru(L"Снимок в папке «Снимки экрана»"),0xe722,0x76deaa);}else warn(ru(L"Не удалось сохранить снимок."));
    }else if(what==Shooter::Text){
        auto px=make_shared<vector<uint32_t>>(static_cast<uint32_t*>(image->pixels),static_cast<uint32_t*>(image->pixels)+size_t(image->width)*image->height);
        int w=image->width,h=image->height;announce(ru(L"Читаю текст…"),0xe8d2,0x7ad1ff);
        try{thread([px,w,h,to=dock]{auto text=new wstring;bool ok=transport::words(px->data(),w,h,*text);if(!PostMessageW(to,WM_APP+48,ok,LPARAM(text)))delete text;}).detach();}catch(const system_error&){}
    }
}
void toggleRecord(recorder::Kind kind){
    auto& s=recorder::state;if(s.kind){s.stop=true;return;}
    bool screen=kind==recorder::Screen;
    if(recorder::start(kind,screen?freshFile(FOLDERID_Videos,ru(L"Запись экрана"),L".mp4"):freshFile(FOLDERID_Music,ru(L"Диктофон"),L".wav"),dock,WM_APP+49)){
        barRecord=L"0:00";paintBar();announce(screen?ru(L"Экран записывается"):ru(L"Диктофон записывает"),0xe7c8,0xff5b55);
    }else warn(ru(L"Не удалось начать запись."));
}
void addEvent(Moment day){
    wstring input,text;Moment when,now=Moment::of(today);
    if(!menu::prompt(nullptr,wstring(ru(L"Событие: "))+dayMonth(day.day,day.month),ru(L"Например: 15:30 Врач. Можно «завтра 9:00 Встреча» или «через 20 минут чай»."),input))return;
    // Words such as "завтра" count from today, a plain time belongs to the chosen day.
    Moment base=now;bool other=day.daysFrom(now)!=0;other=other&&!saysToday(input);
    if(other){base=day;base.hour=base.minute=0;}
    if(!readWhen(input,base,when,text)){when=day;when.hour=-1;when.minute=0;text=input;}
    planner.events.push_back({when,text.empty()?ru(L"Событие"):text});planner.sort();planned();
    announce(when.hour<0?ru(L"Событие записано"):wstring(ru(L"Напомню: "))+dayMonth(when.day,when.month)+L", "+when.time(),0xe787,0x76deaa);
}
wstring alarmText(const Planner::Alarm& a){
    return two(a.hour)+L":"+two(a.minute)+(a.days==0?ru(L"   один раз"):a.days==31?ru(L"   по будням"):a.days==96?ru(L"   по выходным"):ru(L"   каждый день"));
}
void alarmMenu(){
    HMENU h=CreatePopupMenu();POINT p{};screen::pointer(&p);
    for(int i=0;i<int(planner.alarms.size())&&i<12;i++)menu::add(h,10+i,alarmText(planner.alarms[i]).c_str(),0xea8f,planner.alarms[i].on?MF_CHECKED:0);
    if(!planner.alarms.empty())separator(h);
    menu::add(h,1,ru(L"Новый будильник…"),0xe710);menu::add(h,2,ru(L"Удалить выключенные"),0xe74d,all_of(planner.alarms.begin(),planner.alarms.end(),[](auto& a){return a.on;})?MF_GRAYED:0);
    menuOpen=true;int cmd=menu::track(h,p.x,p.y);menuOpen=false;DestroyMenu(h);
    if(cmd>=10&&cmd-10<int(planner.alarms.size())){planner.alarms[cmd-10].on=!planner.alarms[cmd-10].on;planned();}
    else if(cmd==2){erase_if(planner.alarms,[](auto& a){return !a.on;});planned();}
    else if(cmd==1){
        wstring text;int hour=0,minute=0;size_t last=0;
        if(!menu::prompt(nullptr,ru(L"Новый будильник"),ru(L"Например: 7:30, 8:00 по будням, 10:00 по выходным, 9:00 каждый день."),text))return;
        if(text.empty()||!clockAt(split(text),0,hour,minute,last)){warn(ru(L"Не вижу времени. Напишите его так: 7:30."));return;}
        int days=alarmDays(text);
        planner.alarms.push_back({hour,minute,days,true,ru(L"Будильник")});planned();announce(ru(L"Будильник на ")+two(hour)+L":"+two(minute)+ru(L". ПК не должен спать"),0xea8f,0x76deaa);
    }
}
// The alarm rings until it is answered, but two minutes at most. Over a game it only sounds once.
void ring(const wstring& title,const wstring& text,bool alarm){
#ifndef LOCAL_TEST
    wchar_t folder[MAX_PATH]{};GetWindowsDirectoryW(folder,MAX_PATH);
    PlaySoundW((wstring(folder)+(alarm?L"\\Media\\Alarm01.wav":L"\\Media\\Alarm05.wav")).c_str(),nullptr,SND_FILENAME|SND_ASYNC|SND_NODEFAULT|(alarm&&!full?SND_LOOP:0));
#endif
    announce(title+(text.empty()?L"":L": "+text),alarm?0xea8f:0xe787,0xffaa39);
    if(full||menu::Modal::open){if(alarm)SetTimer(dock,18,20000,nullptr);return;}
    if(showingClock&&!locked)clockMode(false); // the question would lie under the clock
    chime::ringing=true;SetTimer(dock,18,120000,nullptr);
    int answer=menu::ask(nullptr,title,text,{ru(L"Готово"),ru(L"Ещё 5 минут")},alarm?0xea8f:0xe787);
    KillTimer(dock,18);PlaySoundW(nullptr,nullptr,0);chime::ringing=false;
    if(answer==2){planner.events.push_back({Moment::at(Moment::of(today).stamp()+5),text.empty()?title:text});planner.sort();planned();}
}
struct Call {wstring title,text;bool alarm;};
// Looks once a minute. A reminder missed while the computer slept is told late, an alarm is not.
vector<Call> due(const Moment& now){
    vector<Call> out;
    for(auto& e:planner.events){
        auto when=e.when;if(when.hour<0){when.hour=9;when.minute=0;}
        if(e.told||now<when)continue;
        e.told=true;if(now.stamp()-when.stamp()<1440)out.push_back({now.stamp()-when.stamp()>5?ru(L"Пропущено в ")+when.time():ru(L"Напоминание"),e.text,false});
    }
    int day=weekday(now.year,now.month,now.day);
    for(auto& a:planner.alarms)if(a.on&&a.hour==now.hour&&a.minute==now.minute&&(!a.days||(a.days>>day&1))){if(!a.days)a.on=false;out.push_back({ru(L"Будильник"),two(a.hour)+L":"+two(a.minute),true});}
    return out;
}
void checkPlans(){
    int told=int(count_if(planner.events.begin(),planner.events.end(),[](auto& e){return e.told;}));auto calls=due(Moment::of(today));
    if(!calls.empty()||told!=count_if(planner.events.begin(),planner.events.end(),[](auto& e){return e.told;}))planned();
    for(auto& c:calls)PostMessageW(dock,WM_APP+47,0,LPARAM(new Call(c)));
}
// The settings travel as an ordinary zip, packed by the tar of Windows. Notes and tasks stay out of it.
constexpr const wchar_t* kept[]={L"settings.ini",L"dock.txt",L"dock-1.txt",L"dock-2.txt",L"places.txt",L"tags.txt",L"logo.png",L"wallpaper.img"};
bool packer(const wstring& arguments){
    wchar_t dir[MAX_PATH]{};GetSystemDirectoryW(dir,MAX_PATH);wstring line=L"\""+wstring(dir)+L"\\tar.exe\" "+arguments;
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION p{};DWORD code=1;
    if(!CreateProcessW(nullptr,line.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&p))return false;
    if(WaitForSingleObject(p.hProcess,20000)==WAIT_OBJECT_0)GetExitCodeProcess(p.hProcess,&code);
    CloseHandle(p.hThread);CloseHandle(p.hProcess);return code==0;
}
bool packSettings(const wstring& file){
    if(prefs.backdrop==3)CopyFileW(Canvas::ownPath().c_str(),(root+L"\\wallpaper.img").c_str(),FALSE);
    wstring names;for(auto n:kept)if(exists(root+L"\\"+n))names+=L" "+wstring(n);
    return !names.empty()&&packer(L"-a -c -f \""+file+L"\" -C \""+root+L"\""+names);
}
bool unpackSettings(const wstring& file){
    wstring dir=root+L"\\restore",old=root+L"\\previous";CreateDirectoryW(dir.c_str(),nullptr);CreateDirectoryW(old.c_str(),nullptr);
    for(auto n:kept)DeleteFileW((dir+L"\\"+n).c_str());
    // Only names from the list are taken, whatever else lies in the file.
    if(!packer(L"-x -f \""+file+L"\" -C \""+dir+L"\" settings.ini")||GetPrivateProfileIntW(L"Dock",L"Bar",-1,(dir+L"\\settings.ini").c_str())<0)return false;
    for(size_t i=1;i<size(kept);i++)packer(L"-x -f \""+file+L"\" -C \""+dir+L"\" "+kept[i]);
    for(auto n:kept){
        wstring now=root+L"\\"+n,fresh=dir+L"\\"+n;CopyFileW(now.c_str(),(old+L"\\"+n).c_str(),FALSE);
        if(exists(fresh))MoveFileExW(fresh.c_str(),now.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_COPY_ALLOWED);
        else if(wcscmp(n,L"wallpaper.img")&&wcscmp(n,L"logo.png"))DeleteFileW(now.c_str()); // a copy lies in "previous"
    }
    RemoveDirectoryW(dir.c_str());return true;
}
bool settingsFile(wchar_t (&file)[1024],bool save){
    OPENFILENAMEW of{sizeof(of)};of.hwndOwner=settings;of.lpstrFile=file;of.nMaxFile=1024;auto kinds=fileKinds({ru(L"Настройки MacDesktop"),L"*.zip"});of.lpstrFilter=kinds.c_str();of.lpstrDefExt=L"zip";
    of.Flags=OFN_NOCHANGEDIR|OFN_HIDEREADONLY|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    return save?GetSaveFileNameW(&of):GetOpenFileNameW(&of);
}
void keepSettings(){
    wchar_t file[1024]{};wcscpy(file,ru(L"MacDesktop настройки.zip"));if(!settingsFile(file,true))return;
    prefs.save();saveOrder(prefs.dockSet);
    if(packSettings(file))announce(ru(L"Настройки сохранены"),0xe74e,0x76deaa);else warn(ru(L"Не удалось сохранить настройки в этот файл."));
}
void returnSettings(){
    wchar_t file[1024]=L"";if(!settingsFile(file,false))return;
    if(menu::ask(settings,ru(L"Вернуть настройки из файла?"),ru(L"Нынешние заменятся. Их копия останется в папке previous."),{ru(L"Вернуть"),ru(L"Отмена")},0xe777)!=1)return;
    if(!unpackSettings(file)){warn(ru(L"В этом файле нет настроек MacDesktop."));return;}
    prefs=Pref{};prefs.load();if(!loadOrder(prefs.dockSet)){prefs.dockSet=0;loadOrder();}
    setLanguage(language());tags.load();loadLogo();setWallpaper(true);theme();dockChanged();apply();syncKeys();syncWin();
    announce(ru(L"Настройки вернулись"),0xe73e,0x76deaa);
}
// Windows has a panel of emoji of its own. It types into the window that had the focus.
void emojiPanel(){
    INPUT in[4]{};for(auto& i:in)i.type=INPUT_KEYBOARD;
    in[0].ki.wVk=in[3].ki.wVk=VK_LWIN;in[1].ki.wVk=in[2].ki.wVk=VK_OEM_PERIOD;in[2].ki.dwFlags=in[3].ki.dwFlags=KEYEVENTF_KEYUP;
    SendInput(4,in,sizeof(INPUT));
}
void perform(int order){
    switch(order){
    case DoShoot:shoot(false);break;
    case DoPick:shoot(true);break;
    case DoFilm:toggleRecord(recorder::Screen);break;
    case DoVoice:toggleRecord(recorder::Voice);break;
    case DoEvent:addEvent(Moment::of(today));break;
    case DoAlarms:alarmMenu();break;
    case DoEmoji:SetTimer(dock,19,220,nullptr);break;
    case DoLook:showSpace(LookPage);break;
    case DoTheme:invoke(27);break;
    case DoAwake:keepAwake(!awake);capsule.report(awake?ru(L"ПК не уснёт"):ru(L"ПК снова может уснуть"),0xec32,0xffd76a,motion::now());motion::frames.request();break;
    case DoMute:if(auto device=audioDevice.endpoint){BOOL off=FALSE;device->GetMute(&off);device->SetMute(!off,nullptr);}break;
    case DoClock:clockMode(true);break;
    case DoTimer:openTimer();break;
    case DoBin:emptyBin();break;
    case DoLock:LockWorkStation();break;
    case DoSleep:powerAction(Launcher::Sleep);break;
    case DoRestart:powerAction(Launcher::Restart);break;
    case DoShutdown:powerAction(Launcher::Shutdown);break;
    case DoCentre:showQuick(false);break;
    case DoCalendar:showQuick(false,Quick::Month);break;
    case DoTodo:addTodo();break;
    case DoRoom:toolWindow(Space::Room,spaceUI.folders[0]);break;
    case DoTwins:toolWindow(Space::Twins,spaceUI.folders[2]);break;
    case DoWidgets:showSpace(WidgetsPage);break;
    case DoDock:showSpace(DockPage);break;
    case DoBar:showSpace(BarPage);break;
    case DoSettings:showSpace(Appearance);break;
    case DoWindows:showWindows();break;
    case DoKeep:windowCommand(525,nullptr);break;
    case DoBack:windowCommand(526,nullptr);break;
    case DoDim:windowCommand(521,nullptr);break;
    }
}
void copyText(const wstring& text){
    if(!OpenClipboard(dock)){warn(ru(L"Буфер обмена занят другой программой."));return;}
    EmptyClipboard();
    HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,(text.size()+1)*sizeof(wchar_t));
    if(h){memcpy(GlobalLock(h),text.c_str(),(text.size()+1)*sizeof(wchar_t));GlobalUnlock(h);if(!SetClipboardData(CF_UNICODETEXT,h))GlobalFree(h);}
    CloseClipboard();
    capsule.report(ru(L"Скопировано: ")+text,0xe8c8,0x76deaa,motion::now());motion::frames.request();
}
void openFound(const Found& f){
    switch(f.kind){
    case Found::Copy:copyText(f.value);break;
    case Found::Program:openApp(f.value);break;
    case Found::Do:perform(f.id);break;
    case Found::Path:openPath(f.value);break;
    case Found::Note:openNote(f.id);break;
    case Found::Web:openPath(webAddress(f.value));break;
    }
}
// Passes a click to the program the icon belongs to. We are in front now, so it may open its window or menu.
void trayClick(int id,bool right){
    static int last=-1;static ULONGLONG when=0;
    const int n=id-Quick::TrayItem;if(n<0||n>=int(quick.trayItems.size()))return;
    const bool twice=!right&&last==n&&GetTickCount64()-when<GetDoubleClickTime();
    last=right||twice?-1:n;when=GetTickCount64();
    POINT p{};screen::pointer(&p);traybox::click(quick.trayItems[n],right,twice,p);
}
void quickAction(int id){
    if(id>=Quick::OtherRow){
        if(id-Quick::OtherRow>=int(quick.found.size()))return;
        auto f=quick.found[id-Quick::OtherRow];closeQuick(true);openFound(f);return;
    }
    if(id==27||id==35||id==37){invoke(id);drawQuick();return;}
    if(id==Quick::Saver){
        if(powerMode.toggle()){quick.saver=PowerMode::saving();drawQuick();}
        else{closeQuick(true);openPath(L"ms-settings:powersleep");}
        return;
    }
    if(id>=Quick::TrayItem){trayClick(id,false);return;}
    if(id==Quick::Awake){keepAwake(!awake);drawQuick();return;}
    if(id>=Quick::Chip&&id<Quick::Chip+5){quick.filter=id-Quick::Chip;quick.match();drawQuick();return;}
    if(id>=Quick::Before&&id<=Quick::After){transport::request(transport::Previous+id-Quick::Before,capsule.song);return;}
    if(id==74){showQuick(false,Quick::Sound);return;}
    if(id==Quick::Back){showQuick(false);return;}
    if(id==Quick::Earlier||id==Quick::Later||id==Quick::Now){
        quick.shift=id==Quick::Now?0:clamp(quick.shift+(id==Quick::Later?1:-1),-1200,1200);quick.day=0;placeQuick();drawQuick();return;
    }
    if(id>Quick::Day&&id<=Quick::Day+31){quick.day=id-Quick::Day;placeQuick();drawQuick();return;}
    if(id>=Quick::Output&&id-Quick::Output<int(mixer.outputs.size())){
        if(!mixer.outputs[id-Quick::Output].now){
            if(!Mixer::choose(mixer.outputs[id-Quick::Output].id)){closeQuick(true);openPath(L"ms-settings:sound");return;}
            mixer.load();quick.level=endpointLevel();
        }
        drawQuick();return;
    }
    const Moment picked=quick.shown();
    closeQuick(true);
    if(id>=Quick::Zone&&id<=Quick::AddZone){chooseZone(id==Quick::AddZone?prefs.zones():id-Quick::Zone);return;}
    if(id>=200&&id<200+mostIcons)launchItem(id-200);
    else if(id==Quick::SoundMore)openPath(L"ms-settings:sound");
    else if(id==Quick::Shoot)perform(DoShoot);
    else if(id==Quick::Record)perform(DoFilm);
    else if(id==Quick::AddEvent)addEvent(picked);
    else if(id==Quick::Alarms)alarmMenu();
    else if(id>=Quick::Event&&id-Quick::Event<int(planner.events.size())){
        auto& e=planner.events[id-Quick::Event];wstring name=e.text;
        if(menu::ask(nullptr,name,e.when.hour<0?ru(L"Весь день"):ru(L"Напомню в ")+e.when.time(),{ru(L"Оставить"),ru(L"Удалить")},0xe787)==2&&id-Quick::Event<int(planner.events.size())){
            planner.events.erase(planner.events.begin()+(id-Quick::Event));planned();}
        showQuick(false,Quick::Month);quickAction(Quick::Day+picked.day);
    }
    else if(id==75)dropdown(10);
    else if(id==76)dropdown(16);
    else if(id==Quick::Night)openPath(L"ms-settings:nightlight");
    else if(id==Quick::Silence)openPath(L"ms-settings:notifications"); // Windows gives programs no switch for these two
    else if(id==77)openPath(L"ms-settings:display");
    else if(id==38)clockMode(true);
    else if(id==146)openTimer();
    else if(id==149&&capsule.song.active())openTimer(true);
    else if(id==106)showSpace(Gallery);
}
LRESULT quickProc(HWND w,UINT msg,WPARAM key,LPARAM pos){
    static int held=-1; // the slider under the pressed button
    if(msg==WM_CLOSE||msg==WM_CANCELMODE||(msg==WM_ACTIVATE&&LOWORD(key)==WA_INACTIVE)){
        closeQuick();return 0;
    }
    if(!quickLayer.wanted)return DefWindowProcW(w,msg,key,pos);
    if(msg==WM_APP+43){if(quick.search){quick.match(true);drawQuick();}return 0;}
    float x=coordX(pos)/popupScale,y=coordY(pos)/popupScale;
    if(msg==WM_KEYDOWN){
        if(key==VK_ESCAPE)closeQuick();
        else if(quick.search&&key==VK_TAB)quickAction(Quick::Chip+(quick.filter+(GetKeyState(VK_SHIFT)<0?4:1))%5);
        else if(quick.search&&key==VK_RIGHT){if(auto more=quick.rest();!more.empty()){quick.query+=more;quick.match();drawQuick();}}
        else if(quick.search&&!quick.matches.empty()){
            if(key==VK_RETURN){quickAction(Quick::rowId(quick.matches[quick.selected]));return 0;}
            if(key==VK_DOWN||key==VK_UP){
                quick.step(key==VK_UP?-1:1,motion::now());
                quickMoving=true;motion::frames.request();
                drawQuick();
            }
        }
        return 0;
    }
    if(msg==WM_CHAR&&quick.search){
        if(key==8&&!quick.query.empty())quick.query.pop_back();
        else if(key>=32&&key!=127&&quick.query.size()<64)quick.query+=wchar_t(key);
        else return 0;
        quick.match();drawQuick();return 0;
    }
    if(msg==WM_RBUTTONUP&&!quick.search&&quick.page==Quick::Tray){trayClick(quick.hit(x,y),true);return 0;}
    if(msg==WM_MOUSEWHEEL&&!quick.search&&quick.page==Quick::Month){
        quickAction(GET_WHEEL_DELTA_WPARAM(key)>0?Quick::Earlier:Quick::Later);return 0;
    }
    if(msg==WM_MOUSEWHEEL&&quick.search&&!quick.matches.empty()){
        if(!quick.wheel(GET_WHEEL_DELTA_WPARAM(key),motion::now()))return 0;
        quickMoving=true;motion::frames.request();
        drawQuick();return 0;
    }
    if(msg==WM_LBUTTONUP&&GetCapture()==w){
        int place=exchange(quick.carried,-1);bool carried=exchange(quick.carrying,false);
        ReleaseCapture();held=-1;
        if(carried){prefs.save();drawQuick();}
        else if(place>=0)quickAction(Quick::tiles[prefs.tile[place]].id);
        return 0;
    }
    if(msg==WM_CAPTURECHANGED){held=-1;quick.carried=-1;if(exchange(quick.carrying,false)){prefs.save();drawQuick();}return 0;}
    if(msg==WM_LBUTTONDOWN||msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
        int hit=msg==WM_MOUSELEAVE?-1:quick.hit(x,y);
        if(msg==WM_LBUTTONDOWN&&!quick.search){
            if(quick.slide(hit,x)>=0){held=hit;SetCapture(w);}
            else if(int n=Quick::tileAt(x,y);quick.page==Quick::Centre&&n>=0){quick.carried=n;quick.grip={x,y};SetCapture(w);return 0;}
        }
        if(GetCapture()==w&&msg!=WM_MOUSELEAVE){
            if(quick.carried>=0){
                // A tile is a button until the pointer has moved.
                if(!quick.carrying&&abs(x-quick.grip.x)+abs(y-quick.grip.y)>9){quick.carrying=true;drawQuick();}
                int n=Quick::tileAt(x,y);
                if(quick.carrying&&n>=0&&n!=quick.carried){
                    int tile=prefs.tile[quick.carried],dir=n>quick.carried?1:-1;
                    for(int i=quick.carried;i!=n;i+=dir)prefs.tile[i]=prefs.tile[i+dir];
                    prefs.tile[n]=tile;quick.carried=n;drawQuick();
                }
                return 0;
            }
            float position=quick.slide(held,x);
            if(position<0)return 0;
            if(held==Quick::Master){
                if(abs(position-quick.level)>=.004f){quick.level=endpointLevel(position);drawQuick();}
            }else if(held==Quick::Light){
                int percent=lround(position*100);
                if(percent!=quick.light){quick.light=percent;brightness.ask(dock,WM_APP+41,percent);drawQuick();}
            }else{mixer.set(held-Quick::App,position);drawQuick();}
            return 0;
        }
        if(msg==WM_LBUTTONDOWN){
            if(hit>=0)quickAction(hit);
            else if(x<12||y<12||x>quick.w()-12||y>quick.h()-12)closeQuick();
            return 0;
        }
        if(hit!=quick.hot){
            quick.hot=hit;
            quick.hover.play(motion::now(),0,1,motion::options.desktop?125:0);
            quickMoving=true;motion::frames.request();
        }
        if(msg==WM_MOUSEMOVE){
            hoverWatch(w);
            SetCursor(LoadCursorW(nullptr,hit<0?IDC_ARROW:IDC_HAND));
        }
        return 0;
    }
    return DefWindowProcW(w,msg,key,pos);
}
void drawLauncher(){
    if(!launcherLayer.image)return;
    auto& c=*launcherLayer.image;c.begin();
    {Transform tr(c,at(0,0,startScale));launcher.draw(c,motion::now(),username);}
    if(c.end()){launcherLayer.dirty=true;launcherLayer.present(motion::now());}
}
void closeLauncher(bool immediate){
    if(!launcherLayer.wanted&&!launcherLayer.dirty)return;
    if(launcherLayer.wanted)launcherClosed=motion::now();
    if(immediate)launcherLayer.cancel();
    else{launcherLayer.aim(false,motion::options.desktop?130:0);launcherLayer.present(motion::now());}
}
// The user closed the menu without choosing anything: a game gets its focus back.
void leaveLauncher(){
    bool front=GetForegroundWindow()==startPanel;
    closeLauncher();
    if(front&&full&&IsWindow(previousActive))SetForegroundWindow(previousActive);
}
// Windows lets a background program come forward only right after some input, so send an empty one.
void takeFocus(HWND w){
    SetForegroundWindow(w);
#ifndef LOCAL_TEST
    if(GetForegroundWindow()!=w){
        INPUT nothing{};nothing.type=INPUT_MOUSE;SendInput(1,&nothing,sizeof(nothing));
        SetForegroundWindow(w);
    }
#endif
    SetFocus(w);
}
void showLauncher(){
    if(!startPanel||showingClock||arranging||greeting)return;
    if(launcherLayer.wanted){leaveLauncher();return;}
    bool seen=popup&&IsWindowVisible(popup);
    hideVolume();closeQuick(true);capsule.unfold(false);
    if(seen&&prefs.glass)DwmFlush();
    launcher.refresh(startPanel,WM_APP+35);launcher.reset();
    float top=(barHeight()+4)*scale,bottom=prefs.side?float(usableBottom):float(layout.y);
    if(IsWindowVisible(startPanel)){launcherLayer.cancel();if(prefs.glass)DwmFlush();}
    startScale=min({scale,(sw-8)/Launcher::width,(bottom-top)/Launcher::height});
    int w=ceil(Launcher::width*startScale),h=ceil(Launcher::height*startScale);
    launcherLayer.set(startPanel,(sw-w)/2,prefs.side?(sh-h)/2:min(int(bottom+44*scale),sh)-h,w,h);
    backdrop(*launcherLayer.image,launcherLayer.x,launcherLayer.y);
    launcherLayer.dy=26*startScale;
    launcherLayer.aim(true,motion::options.desktop?210:0);
    drawLauncher();
    sound(chime::Open);
    launcherShown=motion::now();takeFocus(startPanel);
    revealDock();revealBar(motion::now());motion::frames.request();
}
void tapKey(WORD key){
    INPUT in[2]{};
    for(auto& i:in){i.type=INPUT_KEYBOARD;i.ki.wVk=key;}
    in[1].ki.dwFlags=KEYEVENTF_KEYUP;
    SendInput(2,in,sizeof(INPUT));
}
// Win alone was pressed and Windows did not open Start.
// The menu opens on the monitor with the pointer.
void winMenu(){
    HWND other=launcherLayer.wanted||full?nullptr:copies.under();
    if(!other){showLauncher();return;}
    AllowSetForegroundWindow(ASFW_ANY);PostMessageW(other,screen::message,screen::OpenMenu,0);
}
void winTapped(){
    double t=motion::now();
    if(startOpen||t<swapUntil)return; // Start was faster, swapStart replaces it
    if(showingClock){clockMode(false);return;}
    tapOpened=!launcherLayer.wanted;tapped=t;
    winMenu();
}
// Windows has just opened Start: close it the way the user would and show our menu instead.
void swapStart(){
    double t=motion::now();
    wchar_t type[64]{};GetClassNameW(GetForegroundWindow(),type,64);
    if(!startOpen||t>swapUntil){KillTimer(dock,12);return;}
    // With Ctrl or Shift held, Esc would mean something else. Try again in a moment.
    for(int key:{VK_CONTROL,VK_SHIFT,VK_MENU,VK_LWIN,VK_RWIN})if(GetAsyncKeyState(key)&0x8000)return;
    if(wcscmp(type,L"Windows.UI.Core.CoreWindow"))return;
    KillTimer(dock,12);swapped=true;tapKey(VK_ESCAPE);
}
void startChanged(bool visible){
    double t=motion::now();
    startOpen=visible;winKey.start=visible;
    if(visible){
        swapped=false;
        if(prefs.startMenu&&!showingClock&&t>nativeUntil&&GetTickCount64()-winKey.shortcut>900){
            swapToggle=t-tapped<900?!tapOpened:launcherLayer.wanted||t-launcherClosed<400;
            swapUntil=t+900;SetTimer(dock,12,30,nullptr);swapStart();
        }
        nativeUntil=0;
    }else{
        KillTimer(dock,12);
        if(exchange(swapUntil,0)>t&&exchange(swapped,false)){if(swapToggle)leaveLauncher();else if(!launcherLayer.wanted)winMenu();}
    }
    updateWindows();
}
void powerAction(int id){
    bool restart=id==Launcher::Restart;
    if(id!=Launcher::Sleep&&menu::ask(nullptr,restart?ru(L"Перезагрузить компьютер?"):ru(L"Выключить компьютер?"),
        ru(L"Программы успеют спросить о несохранённом."),{restart?ru(L"Перезагрузить"):ru(L"Выключить"),ru(L"Отмена")},
        restart?0xe777:0xe7e8,true)!=1)return;
    HANDLE token=nullptr;TOKEN_PRIVILEGES p{1,{{{},SE_PRIVILEGE_ENABLED}}};
    if(OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY,&token)){
        LookupPrivilegeValueW(nullptr,L"SeShutdownPrivilege",&p.Privileges[0].Luid);
        AdjustTokenPrivileges(token,FALSE,&p,0,nullptr,nullptr);CloseHandle(token);
    }
    // Not forced: programs may still ask to save.
    if(id==Launcher::Sleep?!SetSuspendState(FALSE,FALSE,FALSE):
       !ExitWindowsEx(restart?EWX_REBOOT:EWX_POWEROFF|EWX_HYBRID_SHUTDOWN,SHTDN_REASON_FLAG_PLANNED))
        warn(ru(L"Windows не разрешила это действие."));
}
void launcherAction(int id){
    if(id>=1000){
        if(id-1000>=int(launcher.view.size()))return;
        int at=launcher.view[id-1000];
        if(at>=Launcher::Folders){launcher.inside=at-Launcher::Folders;launcher.match();drawLauncher();return;}
        wstring app=launcher.apps[at].id;
        closeLauncher();openApp(app);return;
    }
    if(id>=Launcher::Often&&id-Launcher::Often<int(launcher.often.size())){
        wstring app=launcher.apps[launcher.often[id-Launcher::Often]].id;
        closeLauncher();openApp(app);return;
    }
    if(id==Launcher::Field||id==Launcher::Clear){
        if(id==Launcher::Clear){launcher.query.clear();launcher.match();}
        launcher.typing=true;launcher.caretFrom=motion::now();SetTimer(startPanel,2,530,nullptr);drawLauncher();return;
    }
    if(id==Launcher::Back){launcher.inside=-1;launcher.match();drawLauncher();return;}
    if(id<Launcher::Lock)return;
    closeLauncher(id!=Launcher::NativeStart);
    if(id==Launcher::Lock)LockWorkStation();
    else if(id==Launcher::Sleep||id==Launcher::Restart||id==Launcher::Shutdown)powerAction(id);
    else if(id==Launcher::NativeStart){nativeUntil=motion::now()+2000;winKey.passUntil=GetTickCount64()+500;tapKey(VK_LWIN);}
    else if(id==Launcher::Options)showSpace(Appearance);
    else if(id==Launcher::Folder)launchItem(Files);
}
// The menu of a program: the dock and the folders of the Win menu.
void appMenu(const Launcher::App& app){
    HMENU h=CreatePopupMenu();int now=launcher.groupOf(app.id);
    menu::add(h,1,ru(L"Открыть"),0xe8a7);menu::add(h,2,ru(L"Закрепить в доке"),0xe718);separator(h);
    for(int i=0;i<int(launcher.groups.size())&&i<20;i++)menu::add(h,100+i,(ru(L"В папку «")+launcher.groups[i].name+ru(L"»")).c_str(),0xe8b7,now==i?MF_CHECKED:0);
    menu::add(h,3,ru(L"В новую папку…"),0xe8f4,launcher.groups.size()>=40?MF_GRAYED:0);
    if(now>=0)menu::add(h,4,ru(L"Убрать из папки"),0xe77a);
    POINT p{};screen::pointer(&p);menuOpen=true;int cmd=menu::track(h,p.x,p.y);menuOpen=false;DestroyMenu(h);
    if(cmd==1)openApp(app.id);
    else if(cmd==2)pinHere(pinForApp(app.id,app.name),pinEnd());
    else if(cmd==3){
        wstring name;if(!menu::prompt(nullptr,ru(L"Новая папка"),ru(L"Как назвать папку для программ?"),name))return;
        launcher.put(app.id,int(launcher.groups.size()),name.substr(0,40));showLauncher();
    }else if(cmd==4){launcher.put(app.id,-1);showLauncher();}
    else if(cmd>=100&&cmd-100<int(launcher.groups.size())){launcher.put(app.id,cmd-100);showLauncher();}
}
void groupMenu(int group){
    HMENU h=CreatePopupMenu();menu::add(h,1,ru(L"Переименовать папку…"),0xe8ac);menu::add(h,2,ru(L"Разобрать папку"),0xe74d);
    POINT p{};screen::pointer(&p);menuOpen=true;int cmd=menu::track(h,p.x,p.y);menuOpen=false;DestroyMenu(h);
    if(group>=int(launcher.groups.size()))return;
    if(cmd==1){wstring name=launcher.groups[group].name;if(menu::prompt(nullptr,ru(L"Имя папки"),ru(L"Как назвать папку для программ?"),name)){launcher.groups[group].name=name.substr(0,40);launcher.saveGroups();}}
    if(cmd==2){launcher.groups.erase(launcher.groups.begin()+group);launcher.saveGroups();}
    if(cmd)showLauncher();
}
LRESULT launcherProc(HWND w,UINT msg,WPARAM key,LPARAM pos){
    if(msg==WM_APP+33||msg==WM_APP+35){
        if(msg==WM_APP+35)launcher.receive();
        if(launcherLayer.wanted)drawLauncher();
        if(quickLayer.wanted&&quick.search){if(msg==WM_APP+35)quick.match(true);drawQuick();}
        if(deck.open)deck.paint();
        return 0;
    }
    // Another window that is still closing may take the focus right back. A click elsewhere is deliberate.
    if(msg==WM_ACTIVATE&&LOWORD(key)==WA_INACTIVE&&launcherLayer.wanted&&motion::now()-launcherShown<600&&
       !(GetAsyncKeyState(VK_LBUTTON)&0x8000)){SetTimer(w,1,60,nullptr);return 0;}
    if(msg==WM_TIMER&&key==2){if(launcherLayer.wanted&&launcher.typing)drawLauncher();else KillTimer(w,2);return 0;}
    if(msg==WM_TIMER){KillTimer(w,1);if(launcherLayer.wanted&&GetForegroundWindow()!=w)takeFocus(w);return 0;}
    if(msg==WM_CLOSE||msg==WM_CANCELMODE||(msg==WM_ACTIVATE&&LOWORD(key)==WA_INACTIVE)){closeLauncher();return 0;}
    if(!launcherLayer.wanted)return DefWindowProcW(w,msg,key,pos);
    float x=coordX(pos)/startScale,y=coordY(pos)/startScale;
    if(msg==WM_KEYDOWN){
        if(key==VK_ESCAPE){if(launcher.query.empty()&&launcher.inside<0)leaveLauncher();else{launcher.reset();drawLauncher();}}
        else if(key==VK_RETURN){if(launcher.selected>=0)launcherAction(1000+launcher.selected);}
        else if(launcher.key(key,motion::now())){motion::frames.request();drawLauncher();}
        return 0;
    }
    if(msg==WM_CHAR){
        auto& q=launcher.query;
        if(key==8&&!q.empty())q.pop_back();
        else if(key>=32&&key!=127&&q.size()<64&&(key!=32||!q.empty()))q+=wchar_t(key);
        else return 0;
        launcher.match();launcher.typing=true;launcher.caretFrom=motion::now();SetTimer(w,2,530,nullptr);drawLauncher();return 0;
    }
    if(msg==WM_MOUSEWHEEL){launcher.wheel(GET_WHEEL_DELTA_WPARAM(key),motion::now());motion::frames.request();drawLauncher();return 0;}
    if(msg==WM_LBUTTONUP){
        int id=launcher.hit(x,y);
        if(id>=0)launcherAction(id);
        return 0;
    }
    if(msg==WM_RBUTTONUP){
        int id=launcher.hit(x,y)-1000;
        if(id>=0&&id<int(launcher.view.size())){
            int at=launcher.view[id];
            if(at>=Launcher::Folders){closeLauncher();groupMenu(at-Launcher::Folders);return 0;}
            auto app=launcher.apps[at];closeLauncher();appMenu(app);
        }
        return 0;
    }
    if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
        int id=msg==WM_MOUSELEAVE?-1:launcher.hit(x,y);
        if(msg==WM_MOUSEMOVE){hoverWatch(w);SetCursor(LoadCursorW(nullptr,id<0?IDC_ARROW:id==Launcher::Field?IDC_IBEAM:IDC_HAND));}
        if(id!=launcher.hot){launcher.hot=id;drawLauncher();}
        return 0;
    }
    return DefWindowProcW(w,msg,key,pos);
}
void barAction(int id){
    if(id!=6&&id!=7&&id!=8&&id!=17&&id!=22)closeQuick();
    switch(id){
    case 5:menu::ask(nullptr,(wstring(L"MacDesktop ")+version).c_str(),ru(L"Win открывает меню программ.\nПравый клик по доку открывает его меню.\nНаведите курсор на верх экрана, и появится панель.\nВыход: держите Ctrl + Alt + Shift + W три секунды."),{ru(L"Понятно")});break;
    case 6:showQuick(false,Quick::Month);break;
    case 17:showQuick(false,Quick::Month);break;
    case 22:showQuick(false,Quick::Tray);break;
    case 7:showQuick(false);break;
    case 8:showQuick(true);break;
    case 9:speaker();break;
    case 18:barFolded=!barFolded;paintBar();break;
    case 21:recorder::state.stop=true;break;
    case 19:openTimer(true);break;
    case 11:openPath(L"ms-settings:batterysaver");break;
    default:if(id>=0)dropdown(id);
    }
}

void drawGlance(){
    if(!glanceLayer.image)return;
    auto& c=*glanceLayer.image;c.begin();
    {Transform tr(c,at(0,0,glanceScale));glance.draw(c,c.width/glanceScale,c.height/glanceScale);}
    if(c.end()){glanceLayer.dirty=true;glanceLayer.present(motion::now());}
    motion::frames.request();
}
void closeGlance(){
    if(!glanceLayer.wanted)return;
    UnregisterHotKey(dock,2);
    glanceLayer.aim(false,motion::options.desktop?130:0);glanceLayer.present(motion::now());motion::frames.request();
}
void showGlance(const wstring& path,bool explorer){
    if(path.empty()||!glanceWindow)return;
    glanceExplorer=explorer;glance.pictures.s->notify=glanceWindow;glance.pictures.s->message=WM_APP+33;
    glance.look(path);
    if(!glanceLayer.wanted){
        glanceScale=min({scale,sw/1000.f,sh/760.f});int width=lround(940*glanceScale),height=lround(680*glanceScale);
        glanceLayer.set(glanceWindow,(sw-width)/2,(sh-height)/2,width,height);glanceLayer.dy=24*glanceScale;
        if(!IsWindowVisible(glanceWindow))backdrop(*glanceLayer.image,glanceLayer.x,glanceLayer.y);
        glanceLayer.aim(true,motion::options.desktop?190:0);
        if(explorer)RegisterHotKey(dock,2,MOD_NOREPEAT,VK_ESCAPE);
    }
    drawGlance();
}
// Space belongs to us only while a list of files in Explorer is in front. No keyboard hook is needed.
bool spaceHeld=false;
void watchSpace(){
    if(screen::second)return;
    syncKeys();
    HWND front=GetForegroundWindow();
    bool want=prefs.on[SpaceLook]&&!full&&!showingClock&&!arranging&&explorerList(front);
    if(want!=spaceHeld){
        if(want)spaceHeld=RegisterHotKey(dock,1,MOD_NOREPEAT,VK_SPACE);
        else{UnregisterHotKey(dock,1);spaceHeld=false;}
    }
    if(glanceLayer.wanted&&glanceExplorer){
        if(!want){closeGlance();return;}
        if(auto now=explorerChoice(front);!now.empty()&&now[0]!=glance.path)showGlance(now[0],true);
    }
}
void spacePressed(){
    if(glanceLayer.wanted){closeGlance();return;}
    HWND front=GetForegroundWindow();auto chosen=explorerList(front)?explorerChoice(front):vector<wstring>{};
    if(!chosen.empty()){showGlance(chosen[0],true);return;}
    // Nothing is chosen, or a name is being typed: the key goes on to the window.
    UnregisterHotKey(dock,1);spaceHeld=false;tapKey(VK_SPACE);
}
void fileCommand(int cmd){
    auto& u=spaceUI;auto chosen=u.selection();auto here=u.tabs[u.tab].path;
    bool packed=!archiveOf(here).empty(); // inside an archive files can only be copied out
    enum {OpenIt=1,Look,Show,CopyIt,Cut,Paste,NewFolder,Name,Throw,RoomHere,TwinsHere,Columns,Info,Mark=20};
    auto refused=[&]{if(packed)warn(ru(L"Внутри архива ничего изменить нельзя. Сначала скопируйте файлы в обычную папку."));return packed;};
    if(cmd==OpenIt&&u.chosen>=0)invoke(1000+u.chosen,true);
    else if(cmd==Look&&!chosen.empty()){if(glanceLayer.wanted)closeGlance();else showGlance(chosen[0],false);}
    else if(cmd==Show&&!chosen.empty())ShellExecuteW(nullptr,L"open",L"explorer.exe",(L"/select,\""+chosen[0]+L"\"").c_str(),nullptr,SW_SHOW);
    else if((cmd==CopyIt||cmd==Cut)&&!chosen.empty()){
        if(packed&&cmd==Cut){refused();return;}
        if(packed){ // Explorer cannot take such paths, so they are unpacked first
            wstring place=u.folders[2]+L"\\"+stem(archiveOf(here));
            if(menu::ask(settings,ru(L"Распаковать в Загрузки?"),ru(L"Файлы лягут в папку «")+fileName(place)+wstring(ru(L"».")),{ru(L"Распаковать"),ru(L"Отмена")},0xe896)!=1)return;
            CreateDirectoryW(place.c_str(),nullptr);FileJob{FileJob::Copy,chosen,place}.start(settings,WM_APP+45);return;
        }
        if(copyToClipboard(settings,chosen,cmd==Cut)){
            capsule.report((cmd==Cut?ru(L"Вырезано: "):ru(L"Скопировано: "))+to_wstring(chosen.size()),0xe8c8,0x76deaa,motion::now());motion::frames.request();}
    }else if(cmd==Paste){
        if(refused())return;
        auto job=pasteJob(settings,here);
        if(job.kind==FileJob::Move&&!job.from.empty()&&sameName(parentOf(job.from[0]),here))return;
        job.start(settings,WM_APP+45);
    }else if(cmd==NewFolder){
        if(refused())return;
        wstring name;if(!menu::prompt(settings,ru(L"Новая папка"),ru(L"Как её назвать?"),name))return;
        if(!CreateDirectoryW(joined(here,name).c_str(),nullptr))warn(ru(L"Папку создать не удалось. Возможно, такое имя уже есть."));
        u.refresh();
    }else if(cmd==Name&&!chosen.empty()){
        if(refused())return;
        if(chosen.size()>1){u.renaming={};u.renaming.list=chosen;u.openTool(Space::Rename,here);}
        else{
            wstring name=fileName(chosen[0]);if(!menu::prompt(settings,ru(L"Новое имя"),ru(L"Окончание после точки лучше не менять."),name))return;
            vector<wstring> to{joined(here,name)};auto bad=Renaming::problem(chosen,to);
            if(to[0]!=chosen[0]){if(!bad.empty())warn(bad.c_str());else if(!Renaming::apply(chosen,to))warn(ru(L"Переименовать не удалось. Возможно, файл занят другой программой."));else tags.save();}
            u.refresh();
        }
    }else if(cmd==Throw&&!chosen.empty()){
        if(refused())return;
        FileJob{FileJob::Trash,chosen,L""}.start(settings,WM_APP+45);
    }else if(cmd==RoomHere||cmd==TwinsHere)u.openTool(cmd==RoomHere?Space::Room:Space::Twins,here);
    else if(cmd==Columns||cmd==Info){flip(cmd==Columns?FileColumns:FileInfo);u.refresh();}
    else if(cmd>=Mark&&cmd<=Mark+int(size(tagColors))){
        for(auto& p:chosen)tags.set(p,cmd==Mark+int(size(tagColors))?-1:cmd-Mark);
        tags.save();u.rebuild=true;
    }
    redraw();
}
void fileMenu(){
    auto& u=spaceUI;auto chosen=u.selection();const UINT need=chosen.empty()?MF_GRAYED:0;
    bool several=chosen.size()>1,packed=!archiveOf(u.tabs[u.tab].path).empty();
    HMENU h=CreatePopupMenu();
    menu::add(h,1,ru(L"Открыть\tEnter"),0xe8a7,need);menu::add(h,2,ru(L"Посмотреть\tПробел"),0xe890,need);menu::add(h,3,ru(L"Показать в Проводнике"),0xec50,need);separator(h);
    menu::add(h,4,packed?ru(L"Распаковать…"):ru(L"Копировать\tCtrl+C"),0xe8c8,need);
    menu::add(h,5,ru(L"Вырезать\tCtrl+X"),0xe8c6,need);menu::add(h,6,ru(L"Вставить\tCtrl+V"),0xe77f,IsClipboardFormatAvailable(CF_HDROP)?0:MF_GRAYED);
    menu::add(h,8,several?ru(L"Переименовать все…\tF2"):ru(L"Переименовать…\tF2"),0xe8ac,need);menu::add(h,9,ru(L"В корзину\tDel"),0xe74d,need);separator(h);
    int mark=chosen.empty()?-1:tags.of(chosen[0]);
    menu::add(h,15,ru(L"Цветная метка…"),0xe8ec,need);menu::add(h,7,ru(L"Новая папка…"),0xe8f4);separator(h);
    menu::add(h,10,ru(L"Что занимает место"),0xeda2);menu::add(h,11,ru(L"Одинаковые файлы"),0xe8c8);separator(h);
    menu::add(h,12,ru(L"Колонками"),0xe89f,prefs.on[FileColumns]?MF_CHECKED:0);menu::add(h,13,ru(L"Сведения справа"),0xe946,prefs.on[FileInfo]?MF_CHECKED:0);
    POINT p{};screen::pointer(&p);menuOpen=true;int cmd=menu::track(h,p.x,p.y);DestroyMenu(h);
    if(cmd==15){
        h=CreatePopupMenu();for(int i=0;i<int(size(tagColors));i++)menu::add(h,20+i,tagNames[i],0xe8ec,mark==i?MF_CHECKED:0);
        separator(h);menu::add(h,20+int(size(tagColors)),ru(L"Без метки"),0xe711,mark<0?MF_GRAYED:0);
        cmd=menu::track(h,p.x,p.y);DestroyMenu(h);
    }
    menuOpen=false;if(cmd)fileCommand(cmd);
}
// The buttons of the tools that change files.
bool toolCommand(int id){
    auto& u=spaceUI;auto& r=u.renaming;
    if(id==901&&u.tool==Space::Rename){
        auto to=r.targets();auto bad=Renaming::problem(r.list,to);
        if(!bad.empty())warn(bad.c_str());
        else if(!Renaming::apply(r.list,to))warn(ru(L"Переименовать не удалось, все имена остались прежними. Возможно, файл занят другой программой."));
        else{r.made=to;u.focus=-1;tags.save();}
        redraw();return true;
    }
    if(id==902&&u.tool==Space::Rename){
        if(Renaming::problem(r.made,r.list).empty()&&Renaming::apply(r.made,r.list)){r.made.clear();tags.save();}else warn(ru(L"Вернуть имена не удалось: файлы с тех пор изменились."));
        redraw();return true;
    }
    if(id==904&&u.tool==Space::Twins&&!u.doomed.empty()){
        vector<wstring> list;for(int i:u.doomed)list.push_back(u.digger.rows[i].path);
        if(menu::ask(settings,ru(L"Отправить копии в корзину?"),ru(L"Файлов: ")+to_wstring(list.size())+ru(L". По одному из каждой группы останется."),{ru(L"В корзину"),ru(L"Отмена")},0xe74d,true)==1)
            FileJob{FileJob::Trash,list,L""}.start(settings,WM_APP+45);
        return true;
    }
    return false;
}
// A file from an archive is opened as a copy in the folder for temporary files.
wstring unpacked;
void openPacked(const wstring& path){
    wchar_t temp[MAX_PATH+2]{};GetTempPathW(MAX_PATH+1,temp);
    wstring place=wstring(temp)+L"MacDesktop";CreateDirectoryW(place.c_str(),nullptr);
    place+=L"\\"+to_wstring(GetTickCount64());if(!CreateDirectoryW(place.c_str(),nullptr))return;
    unpacked=place+L"\\"+fileName(path);FileJob{FileJob::Copy,{path},place}.start(settings,WM_APP+46);
}
// The sliders of the settings and of the files.
void slideTo(int id,float v){
    if(id==Space::IconSlider){
        const int px=lround(32+96*v);if(px==prefs.iconSize)return;
        prefs.iconSize=px;refitDock();
    }else prefs.fileSize=lround(48+112*v);
    redraw();
}
LRESULT CALLBACK workspaceProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    auto& u=spaceUI;
    auto hit=[&]{return u.hit(coordX(b)/panelScale,coordY(b)/panelScale);};
    switch(msg){
    case WM_APP+21:
        if(u.page==Manager&&u.listing.receive(u.entries,u.failed)){
            u.rebuild=true;u.chosen=-1;u.marked.clear();redraw();
        }
        if(bool bad=false;u.page==Manager&&(u.above.receive(u.aboveItems,bad)||u.below.receive(u.belowItems,bad)))redraw();
        return 0;
    case WM_APP+44:u.digger.receive();redraw();return 0;
    case WM_APP+45: // files were copied, moved or thrown away
        if(u.page==Manager){if(u.tool==Space::Twins)u.openTool(Space::Twins,u.toolPath);else if(!u.tool)u.refresh();redraw();}
        lookAtBin();return 0;
    case WM_APP+46:if(a&&exists(unpacked)){SetFileAttributesW(unpacked.c_str(),FILE_ATTRIBUTE_READONLY);openPath(unpacked);}return 0;
    case WM_APP+31:if(u.page==AlbumsPage||u.page==Gallery)redraw();return 0;
    case WM_APP+32:u.albums.receive();redraw();return 0;
    case WM_GETMINMAXINFO:{
        auto data=(MINMAXINFO*)b;
        data->ptMinTrackSize={min(835L*LONG(GetDpiForWindow(w))/96,LONG(sw)),min(620L*LONG(GetDpiForWindow(w))/96,LONG(sh-56))};
        return 0;}
    case WM_SYSCOMMAND:
        if((a&0xfff0)==SC_MINIMIZE&&motion::options.fold&&!IsIconic(w)){
            foldWindow();
            if(fold.bitmap){
                BOOL off=TRUE;DwmSetWindowAttribute(w,DWMWA_TRANSITIONS_FORCEDISABLED,&off,sizeof(off));
                LRESULT result=DefWindowProcW(w,msg,a,b);
                off=FALSE;DwmSetWindowAttribute(w,DWMWA_TRANSITIONS_FORCEDISABLED,&off,sizeof(off));
                return result;
            }
        }
        break;
    case WM_CLOSE:
        foldWindow();ShowWindow(w,SW_HIDE);transition.finish();workImage.reset();u.clearEntries();u.albums.close();return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);
        RECT r;GetClientRect(w,&r);
        if(r.right>0&&r.bottom>0&&!IsIconic(w)){
            auto title=u.page==Manager?ru(L"Файлы — MacDesktop"):u.page==Library?
                ru(L"Приложения — MacDesktop"):u.page==AlbumsPage?ru(L"Фото — MacDesktop"):ru(L"MacDesktop — Настройки");
            wchar_t caption[96]{};GetWindowTextW(w,caption,96);
            if(wcscmp(title,caption))SetWindowTextW(w,title);
            panelScale=min({GetDpiForWindow(w)/96.f,r.right/820.f,r.bottom/557.f});
            if(!workImage||workImage->width!=r.right||workImage->height!=r.bottom){
                workImage=make_unique<Canvas>(r.right,r.bottom);
                workDirty=true;
            }
            double t=motion::now();
            auto& c=*workImage;
            if(workDirty){
                workDirty=false;c.begin();
                {Transform tr(c,at(0,0,panelScale));u.paint(c,r.right/panelScale,r.bottom/panelScale,t);}
                if(!c.end()){workImage.reset();EndPaint(w,&ps);return 0;}
                workAnimating=u.animating(t);
                if(workAnimating)motion::frames.request();
            }
            auto& result=transition.compose(c,t);
            BitBlt(dc,0,0,r.right,r.bottom,result.dc,0,0,SRCCOPY);
        }
        EndPaint(w,&ps);return 0;}
    case WM_SIZE:
        if(a==SIZE_MINIMIZED){transition.finish();workImage.reset();}
        else {fold.clear();workDirty=true;InvalidateRect(w,nullptr,FALSE);}
        return 0;
    case WM_DPICHANGED:{
        auto r=(RECT*)b;SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER);return 0;}
    case WM_CAPTURECHANGED:
        if(u.sliding>=0){u.sliding=-1;prefs.save();}
        if(plan.held>=0){plan.held=-1;redraw();}
        return 0;
    case WM_LBUTTONUP:if(GetCapture()==w)ReleaseCapture();return 0;
    case WM_MOUSEMOVE:{
        if(u.sliding>=0&&GetCapture()==w){slideTo(u.sliding,u.slide(u.sliding,coordX(b)/panelScale));return 0;}
        if(plan.held>=0&&GetCapture()==w){
            float x=(coordX(b)/panelScale-u.desk.x)/u.mapK,y=(coordY(b)/panelScale-u.desk.y)/u.mapK;
            plan.move(plan.held,x-plan.gripX,y-plan.gripY);plan.changed=true;
            SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));redraw();return 0;
        }
        int id=hit();
        if(id!=u.hot){u.hover(id);redraw();}
        if(id>=0)SetCursor(LoadCursorW(nullptr,id>=23&&id<=25?IDC_IBEAM:IDC_HAND));
        hoverWatch(w);return 0;}
    case WM_MOUSELEAVE:u.hover(-1);redraw();return 0;
    case WM_RBUTTONUP:
        if(int i=hit()-660;u.page==WidgetsPage&&i>=0&&i<WidgetKinds){cardMenu(i);return 0;}
        if(u.page==Manager&&!u.tool&&coordX(b)>200*panelScale){
            int id=hit();
            if(id>=1000&&!u.marked.count(id-1000)){u.marked.clear();u.chosen=id-1000;}
            else if(id<0){u.marked.clear();u.chosen=-1;}
            redraw();UpdateWindow(w);fileMenu();
        }
        return 0;
    case WM_LBUTTONDOWN:
        if(int id=hit();u.slide(id,0)>=0){u.sliding=id;SetCapture(w);slideTo(id,u.slide(id,coordX(b)/panelScale));return 0;}
        if(int i=hit()-660;u.page==WidgetsPage&&i>=0&&i<WidgetKinds){
            plan.held=i;
            plan.gripX=(coordX(b)/panelScale-u.desk.x)/u.mapK-plan.x[i];
            plan.gripY=(coordY(b)/panelScale-u.desk.y)/u.mapK-plan.y[i];
            SetCapture(w);redraw();return 0;
        }
        invoke(hit());return 0;
    case WM_LBUTTONDBLCLK:{
        int id=hit();
        if(id>=1000){if(id==1000+u.chosen)invoke(id,true);}
        // Quick clicks on a button all count. An app icon must not start its app twice.
        else if(id>=0&&(id<200||id>=200+Count))invoke(id);
        return 0;}
    case WM_MOUSEWHEEL:
        if(u.page==Manager&&(a&MK_CONTROL)){prefs.fileSize=clamp(prefs.fileSize+(GET_WHEEL_DELTA_WPARAM(a)>0?8:-8),48,160);prefs.save();redraw();return 0;}
        if(u.page==Manager){u.wheel(GET_WHEEL_DELTA_WPARAM(a));redraw();}
        if(u.page==Gallery){u.goToRow(u.scroll+(GET_WHEEL_DELTA_WPARAM(a)>0?-1:1));redraw();}
        if(u.page==AlbumsPage){
            int by=GET_WHEEL_DELTA_WPARAM(a);
            if(u.albums.photo<0)u.scrollAlbum(u.albums.scroll-by*1.1f);
            else if(abs(by)>=WHEEL_DELTA)u.albums.step(by>0?-1:1);
            redraw();
        }
        return 0;
    case WM_XBUTTONDOWN:if(u.page==AlbumsPage&&GET_XBUTTON_WPARAM(a)==XBUTTON1)invoke(390);if(u.page==Manager)invoke(GET_XBUTTON_WPARAM(a)==XBUTTON1?42:43);return TRUE;
    case WM_TIMER:
        KillTimer(w,1);
        if(u.focus==24&&u.location.size()>=2&&u.location!=meteo::city){meteo::find(u.location,false,dock);redraw();}
        return 0;
    case WM_KEYDOWN:{
        bool ctrl=GetKeyState(VK_CONTROL)<0;
        if(u.page==AlbumsPage&&u.albumKey(a)){redraw();return 0;}
        if(a==VK_ESCAPE&&glanceLayer.wanted){closeGlance();return 0;}
        if(u.page==Manager&&u.tool){
            if(a==VK_ESCAPE)invoke(900);
            else if(a==VK_RETURN&&u.tool==Space::Rename&&u.renaming.made.empty()&&!u.renaming.pattern.empty())invoke(901);
            else if(a==VK_DOWN||a==VK_UP||a==VK_NEXT||a==VK_PRIOR){u.goToRow(u.scroll+(a==VK_DOWN?1:a==VK_UP?-1:a==VK_NEXT?u.rows:-u.rows));redraw();}
            return 0;
        }
        if(a==VK_ESCAPE){if(u.focus>=0||!u.filter.empty()||u.chosen>=0){
            if(u.focus==24){u.location=meteo::city;meteo::forget();KillTimer(w,1);}
            u.focus=u.chosen=-1;u.filter.clear();u.resetScroll();redraw();
        }else SendMessageW(w,WM_CLOSE,0,0);}
        else if(ctrl&&a=='F'&&(u.page==Manager||u.page==Library)){u.focus=23;u.chosen=-1;redraw();}
        else if(a==VK_RETURN&&u.focus==24)invoke(40);
        else if(u.page==Manager){
            if(!ctrl&&(u.focus<0||a==VK_DOWN)&&u.selectFile(a)){
                if(glanceLayer.wanted&&!glanceExplorer&&u.chosen>=0)showGlance(u.pathOf(u.chosen),false);
                redraw();return 0;
            }
            if(u.focus<0){
                if(ctrl&&a=='A'){u.marked.clear();u.marked.insert(u.view.begin(),u.view.end());redraw();}
                int cmd=ctrl?(a=='C'?4:a=='X'?5:a=='V'?6:0):a==VK_SPACE?2:a==VK_F2?8:a==VK_DELETE?9:0;
                if(cmd){fileCommand(cmd);return 0;}
            }
            if(ctrl&&a=='T')invoke(47);
            if(ctrl&&a=='W'){if(u.tabs.size()>1)invoke(350+u.tab);else SendMessageW(w,WM_CLOSE,0,0);}
            if(a==VK_F5)invoke(46);
            if(a==VK_BACK&&u.focus<0)invoke(44);
            if(a==VK_RETURN&&u.focus<0&&u.canOpenChosen())invoke(1000+u.chosen,true);
        }
        return 0;}
    case WM_CHAR:
        if(u.focus==25){
            auto& s=u.renaming.pattern;
            if(a==8){if(!s.empty())s.pop_back();}else if(a>=32&&a!=127&&s.size()<100)s+=wchar_t(a);
            redraw();return 0;
        }
        if(u.focus==23||u.focus==24){
            auto& s=u.focus==23?u.filter:u.location;
            if(a==8&&!s.empty())s.pop_back();
            else if(a>=32&&a!=127&&s.size()<64)s+=wchar_t(a);
            else return 0;
            if(u.focus==24){meteo::forget();SetTimer(w,1,450,nullptr);}
            u.chosen=-1;u.resetScroll();redraw();
        }
        return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}

void pointDock(int item,float along=0){
    float focus=layout.pointer(item,along);
    if(layout.hover==item&&abs(layout.focus-focus)<.002f)return;
    if(item!=layout.hover){
        hideTip();layout.hover=item;
        if(item>=0&&dragIndex<0)SetTimer(dock,2,380,nullptr);
        if(item>=0&&peek.item>=0&&peek.item!=order[item])closePeek();
    }
    layout.focus=focus;moveDock();
}
void frame(){
    using namespace motion;
    double t=now();
    frames.previous=t;frames.pending=false;
    helloFrame(t);
    playerLayer.present(t);
    if(!playerLayer.wanted&&!playerLayer.dirty&&playerLayer.image){playerLayer.image.reset();stage.forget();}
    auto shines=[t](Glint& g,motion::Layer& l){return l.wanted&&l.image&&g.step(t,*l.image);};
    const bool menuLit=shines(glints[2],launcherLayer),quickLit=shines(glints[1],quickLayer);
    auto menuFrame=[&]{
        if(launcherLayer.wanted&&(menuLit||launcher.glide.active(t))){drawLauncher();if(launcher.glide.active(t))frames.request();}
        else launcherLayer.present(t);
    };
    auto quickFrame=[&]{
        if((quickMoving||quickLit)&&quickLayer.wanted){
            quickMoving=quick.hover.active(t)||quick.marker.active(t);drawQuick();
            if(quickMoving)frames.request();
        }else {quickMoving=false;quickLayer.present(t);}
    };
    if(full){fadeWindow(t,true);if(prefs.islandFull)paintCapsule(t);quickFrame();menuFrame();barLayer.present(t);return;}
    paintCapsule(t);
    if(soundLayer.dirty||volumeMoving){volumeMoving=volume.level.active(t);paintVolume(t);}
    quickFrame();menuFrame();
    const bool dockLit=shines(glints[0],dockLayer);
    bool updateDock=(dockMoving||dockLit)&&(dockLayer.wanted||dockLayer.dirty);
    bool updateBar=barMoving&&prefs.panel&&!showingClock;
    if(dockMoving){
        dockMoving=layout.advance(t);
        if(dockMoving)frames.request();
    }
    if(updateDock)paintDock(t);
    if(barMoving){
        barMoving=any_of(begin(barGlow),end(barGlow),[t](auto& glow){return glow.active(t);});
        paintBar();
        if(barMoving)frames.request();
    }
    if(!updateDock)dockLayer.present(t);
    if(!updateBar)barLayer.present(t);
    for(auto* layer:{&tipLayer,&clockLayer,&powerLayer,&arrangeLayer,&glanceLayer})layer->present(t);
    if(!glanceLayer.wanted&&!glanceLayer.dirty&&glanceLayer.image){glanceLayer.image.reset();glance.pictures.clear();glance.path.clear();glance.text.clear();}
    // A closed panel needs its glass no more: the next opening looks under it anew.
    if(!quickLayer.wanted&&!quickLayer.dirty)quickShot.reset();
    for(auto* layer:{&quickLayer,&launcherLayer,&soundLayer})if(!layer->wanted&&!layer->dirty&&layer->image&&layer->image->behind){layer->image->behind.reset();layer->image->dropPanes();}
    for(auto& card:cards)card.present(t);
    if(!showingClock&&!clockLayer.dirty)clockLayer.image.reset();
    if(!arranging&&!arrangeLayer.dirty)arrangeLayer.image.reset();
    fold.frame(t);deck.frame(t);shade.frame(t);
    fadeWindow(t);calc::window.frame(t);
    if(IsWindowVisible(settings)&&!IsIconic(settings)){
        if(spaceUI.animating(t)||workAnimating)redraw();
        else if(transition.before)InvalidateRect(settings,nullptr,FALSE);
    }
}
// Map only visible top-level windows. No injection, process handles or keyboard hooks.
wstring appId(HWND w){
    IPropertyStore* store=nullptr;PROPVARIANT v;PropVariantInit(&v);wstring id;
    if(SUCCEEDED(SHGetPropertyStoreForWindow(w,IID_PPV_ARGS(&store)))&&SUCCEEDED(store->GetValue(PKEY_AppUserModel_ID,&v))&&v.vt==VT_LPWSTR)id=v.pwszVal;
    PropVariantClear(&v);drop(store);return id;
}
void countUnread(){
    auto fresh=badges;fresh.fill(0);
    if(prefs.on[DockBadges])for(int i=0;i<int(pins.size());i++){
        if(browser(pins[i].exe))continue; // there the number belongs to a page
        for(HWND w:itemWindows[Count+i]){
            wchar_t title[200]{};GetWindowTextW(w,title,200);
            fresh[Count+i]=max(fresh[Count+i],unread(title,pins[i].name));
        }
    }
    if(fresh!=badges){badges=fresh;paintDock();}
}
void welcome(const vector<HWND>& strangers);
void runningItems(){
    static const pair<const wchar_t*,int> knownApps[]={
        {L"chrome.exe",Web},{L"msedge.exe",Web},{L"notepad.exe",Editor},
        {L"Taskmgr.exe",Tasks},
        {L"mspaint.exe",Paint},{L"WindowsTerminal.exe",Terminal},{L"SystemSettings.exe",Windows},
        {L"WindowsCamera.exe",Camera},{L"WinStore.App.exe",Store}
    };
    static map<DWORD,int> ids;ids.clear();
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snap==INVALID_HANDLE_VALUE)return;
    PROCESSENTRY32W entry{sizeof(entry)};
    if(Process32FirstW(snap,&entry))do{
        for(int i=0;i<int(pins.size());i++)
            if(!pins[i].exe.empty()&&sameName(entry.szExeFile,fileName(pins[i].exe))){ids.emplace(entry.th32ProcessID,Count+i);break;} // a pin wins over the built-in icon
        for(auto [base,id]:knownApps)if(inDock(id)&&!guests.count(id)&&!_wcsicmp(entry.szExeFile,base)){ids.emplace(entry.th32ProcessID,id);break;}
    }while(Process32NextW(snap,&entry));
    CloseHandle(snap);
    for(auto& list:itemWindows)list.clear();
    static vector<HWND> strangers;strangers.clear();
    EnumWindows([](HWND w,LPARAM)->BOOL{
        if(!IsWindowVisible(w)||GetWindow(w,GW_OWNER)||(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))return TRUE;
        // Store apps such as Windows settings live inside a frame that belongs to another process.
        HWND core=FindWindowExW(w,nullptr,L"Windows.UI.Core.CoreWindow",nullptr);
        DWORD pid=0;GetWindowThreadProcessId(core?core:w,&pid);
        DWORD cloaked=0;DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof(cloaked));
        wchar_t kind[32]{};GetClassNameW(w,kind,32);
        if(pid==GetCurrentProcessId()||cloaked||!GetWindowTextLengthW(w)||!wcsncmp(kind,L"MacDesktop.",11))return TRUE; // ours, or of our copy on another monitor
        int item=-1;
        if(auto found=ids.find(pid);found!=ids.end())item=found->second;
        wchar_t type[32]{};GetClassNameW(w,type,32);
        if(prefs.on[UseExplorer]&&!wcscmp(type,L"CabinetWClass"))item=Files;
        // Store apps are known by their identity, not by a file.
        if(any_of(pins.begin(),pins.end(),[](auto& p){return p.exe.empty();}))if(auto id=appId(w);!id.empty())
            for(int i=0;i<int(pins.size());i++)if(pins[i].exe.empty()&&pins[i].target==L"shell:AppsFolder\\"+id)item=Count+i;
        if(item>=0)itemWindows[item].push_back(w);
        else if(wcscmp(type,L"Progman")&&wcscmp(type,L"WorkerW"))strangers.push_back(w);
        return TRUE;
    },0);
    welcome(strangers);
    countUnread();
}
// The dock got wider or narrower. Everything else on the screen stays as it is.
void refitDock(){
    closePeek();hideTip(true);lookSoon(200);
    layout.fit(sw,sh,usableBottom,scale);
    dockLayer.set(dock,layout.x,layout.y,layout.w,layout.h);
    dockLayer.dy=prefs.side?0:layout.h*.69f;dockLayer.dx=prefs.side==1?layout.w*.69f:prefs.side==2?-layout.w*.69f:0;
    if(auto shot=ownShot(dockPlace()))takeShot(dockShot,shot);
    if(!full&&!showingClock)paintDock();
}
// Open programs that are not pinned come into the dock, and those that were closed leave it.
void welcome(const vector<HWND>& strangers){
    if(dragIndex>=0||menuOpen)return; // the places must not move under the pointer
    bool changed=false;
    for(int j=leftEnd();j-->0;){
        int id=order[j];
        if(id<Count||!guests.count(id)||!itemWindows[id].empty())continue;
        removeItem(j);move(itemWindows.begin()+id+1,itemWindows.end(),itemWindows.begin()+id);itemWindows.back().clear();changed=true;
    }
    for(HWND w:strangers){
        auto ex=GetWindowLongPtrW(w,GWL_EXSTYLE);RECT r{};
        if((ex&(WS_EX_NOACTIVATE|WS_EX_TRANSPARENT))||!GetWindowRect(w,&r)||(!IsIconic(w)&&(r.right-r.left<40||r.bottom-r.top<40)))continue;
        Pin p;wstring from=exeOf(w);
        if(sameName(fileName(from),L"ApplicationFrameHost.exe")){
            auto id=appId(w);IShellItem* item=nullptr;PWSTR name=nullptr;if(id.empty())continue;
            p.target=L"shell:AppsFolder\\"+id;
            if(SUCCEEDED(SHCreateItemFromParsingName(p.target.c_str(),nullptr,IID_PPV_ARGS(&item)))&&SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY,&name)))p.name=name;
            CoTaskMemFree(name);drop(item);
        }else if(!from.empty())p={from,from,programName(from)};
        if(p.name.empty())continue;
        int id=-1;
        for(int i=0;i<int(pins.size());i++)if(sameName(pins[i].target,p.target))id=Count+i;
        if(id<0){
            if(!addPin(move(p),leftEnd()))continue;
            id=Count+int(pins.size())-1;guests.insert(id);changed=true;
        }
        itemWindows[id].push_back(w);
    }
    if(!changed)return;
    badges.fill(0);for(int i=0;i<mostIcons;i++)running[i]=!itemWindows[i].empty();
    refitDock();
}
// The windows of MacDesktop itself come and go in the same way.
void ownGuests(const array<bool,mostIcons>& state){
    if(dragIndex>=0||menuOpen)return;
    bool changed=false;
    for(int id:{int(Settings),int(Photos),int(Notes),int(Calc)}){
        if(state[id]&&!inDock(id)){order.insert(order.begin()+leftEnd(),id);guests.insert(id);changed=true;}
        else if(!state[id]&&guests.count(id)){erase(order,id);guests.erase(id);changed=true;}
    }
    if(changed)refitDock();
}
// What the capsule reports about the computer itself.
void sense(){
    double t=motion::now();
    auto say=[&](wstring text,wchar_t glyph,Color tone){capsule.report(move(text),glyph,tone,t);motion::frames.request();};
    if(auto what=transfer.update();what&&prefs.on[SeeDownloads]){
        if(what==Transfer::Finished)say(ru(L"Скачано: ")+transfer.name,0xe73e,0x63e2ac);
        else say(transfer.name.empty()?ru(L"Скачивается файл"):ru(L"Скачивается: ")+transfer.name,0xe896,0x7ad1ff);
    }
    static wstring shown;
    if(wstring now=transfer.shown()&&prefs.on[SeeDownloads]?amount(transfer.size):L"";now!=shown){shown=now;paintDock();}
    bool mic=privacy.mic,camera=privacy.camera;
    if(privacy.update()){
        if(prefs.on[SeePrivacy]&&privacy.camera&&!camera)say(ru(L"Камера включена"),0xe714,0x3ddc6b);
        else if(prefs.on[SeePrivacy]&&privacy.mic&&!mic)say(ru(L"Микрофон включён"),0xe720,0xff9f0a);
        capsule.changed=true;motion::frames.request();
    }
    if(prefs.panel&&prefs.on[BarLoad]&&barLayer.wanted&&!full){
        int before=load.cpu/7*100+load.ram/7;
        if(load.take(t)&&before!=load.cpu/7*100+load.ram/7)paintBar();
    }
    if(prefs.on[NetSpeed]&&t-net.at>=1000){
        bool was=net.shown();net.take(NetWatch::received(),t);
        if(was||net.shown()){capsule.changed=true;motion::frames.request();}
    }
}
void senseKeys(){
    HWND front=GetForegroundWindow();DWORD pid=0,id=front?GetWindowThreadProcessId(front,&pid):0;
    if(!id||pid==GetCurrentProcessId())return;
    auto say=keyWatch.update(front,GetKeyboardLayout(id),GetKeyState(VK_CAPITAL)&1);
    static HKL shown=nullptr;
    if(keyWatch.layout&&shown!=keyWatch.layout){
        shown=keyWatch.layout;wchar_t tag[LOCALE_NAME_MAX_LENGTH]{},code[16]{};
        if(LCIDToLocaleName(LOWORD(shown),tag,LOCALE_NAME_MAX_LENGTH,0)&&GetLocaleInfoEx(tag,LOCALE_SISO639LANGNAME,code,16)){
            CharUpperBuffW(code,DWORD(wcslen(code)));barLanguage=code;if(prefs.on[BarLang])paintBar();
        }
    }
    if(say.empty()||!prefs.on[SeeKeys])return;
    capsule.report(say,say.starts_with(L"Caps")?0xe84a:0xe775,0xb7afff,motion::now());motion::frames.request();
}
void tick(){
    if(stopping())return;
    audioDevice.attach(dock,motion::now());
    if(!audioDevice.changed.empty())capsule.report(exchange(audioDevice.changed,L""),audioDevice.headphones?0xe7f6:0xe7f5,0x7ad1ff,motion::now());
    sense();senseKeys();watchSpace();
    // Without the focus the menu would not notice a click elsewhere.
    if(launcherLayer.wanted&&GetForegroundWindow()!=startPanel&&motion::now()-launcherShown>700)closeLauncher();
    if(auto m=menu::Modal::open;m&&m->closeOnLeave&&GetForegroundWindow()!=m->w)m->finish(0);
    if(askLater&&!full&&!showingClock&&!locked&&!greeting)askCity();
    SYSTEMTIME next;GetLocalTime(&next);
    bool minute=next.wMinute!=today.wMinute||next.wHour!=today.wHour||next.wDay!=today.wDay;
    bool newDay=next.wDay!=today.wDay;today=next;
    refreshCards();
    if(minute){
        if(!screen::second){checkPlans();evening(false);}
        feedCards();
        if(showingClock)clockPaint();
        else {paintBar();paintWidgets();if(newDay){paintDock();redraw();}}
        if(weatherShown())meteo::update(dock);
    }
    if(wstring now=recorder::state.kind?recorder::clock(motion::now()):L"";now!=barRecord){barRecord=now;if(barLayer.wanted)paintBar();}
    if(full||showingClock){updateWindows();return;}
    if(prefs.wall&&(wallMinute!=dayMinute()||wallScene!=wallNow()))setWallpaper();
    liveWall();
    static HWND last=nullptr;static int glassTurn=0;
    if(!walls::player.name.empty()&&!walls::player.paused&&++glassTurn%5==0)lookSoon(1); // the picture under the glass has moved
    // A program closed in the background does not change the active window.
    bool gone=false;
    for(auto& list:itemWindows)for(HWND w:list)gone=gone||!IsWindowVisible(w);
    static int turn=0;
    if(gone||last!=previousActive||turn%12==0){last=previousActive;runningItems();}
    if(++turn%5==0)countUnread();
    if(!screen::second){copies.watch();if(turn%50==1)copies.sync(prefs.on[AllScreens]);}
    if(turn%50==1){
        lookAtBin();
        if(bool here=Bluetooth::present();here!=bluetoothHere){bluetoothHere=here;paintBar();}
    }
    if(int n=binItems;n>=0&&bool(n)!=binFull){binFull=n;if(dockLayer.image)dockLayer.image->atlasDay=-1;paintDock();}
    auto state=running;
    for(int i=0;i<mostIcons;i++)state[i]=!itemWindows[i].empty();
    state[Settings]=IsWindowVisible(settings)&&spaceUI.page!=Manager&&spaceUI.page!=Library&&spaceUI.page!=AlbumsPage;
    state[Photos]=IsWindowVisible(settings)&&spaceUI.page==AlbumsPage;
    state[Notes]=screen::second?FindWindowW(L"MacDesktop.Notes",nullptr)!=nullptr:notes::window.active();state[Calc]=calc::window.w!=nullptr;
    state[Apps]=IsWindowVisible(settings)&&spaceUI.page==Library;
    state[Files]=state[Files]||(IsWindowVisible(settings)&&spaceUI.page==Manager);
    ownGuests(state);
    if(state!=running){running=state;paintDock();}
    updateWindows();
}
// The process of another monitor has written settings or lists. They are read again and never written from here.
unsigned stale=0;
void reread(){
    if(widgetDrag.index>=0||arranging||menuOpen||dragIndex>=0||plan.held>=0||spaceUI.sliding>=0||quick.carrying||launcherLayer.wanted){SetTimer(dock,21,400,nullptr);return;}
    KillTimer(dock,21);unsigned what=exchange(stale,0);
    if(what&screen::Settings){
        auto look=[]{return tuple(prefs.wall,prefs.backdrop,prefs.daylight,prefs.on[WeatherWall],prefs.on[DailyWall],prefs.on[MovingWall],prefs.on[WallAccent],prefs.wallHidden,Canvas::ownName);};
        const auto before=look();const auto art=Canvas::artName;const auto edition=Canvas::ownEdition;const int set=prefs.dockSet;
        prefs=Pref{};prefs.load();loadLogo();
        const auto now=look();
        if(get<8>(before)==get<8>(now)&&art==Canvas::artName)Canvas::ownEdition=edition; // the same pictures: no need to read them again
        if(prefs.dockSet!=set)what|=screen::Order;
        if(before!=now)setWallpaper();
        if(!screen::second)copies.sync(prefs.on[AllScreens]);
        syncTray();theme();syncKeys();syncWin();watchSong();feedCards();notes::window.redraw();calc::window.redraw();
    }
    if(what&screen::Order){
        if(!loadOrder(prefs.dockSet))loadOrder();
        badges.fill(0);running.fill(false);for(auto& list:itemWindows)list.clear();
    }
    if(what&screen::Plans)planner.load();
    if(what&screen::Marks){tags.load();launcher.loadGroups();}
    if(what&screen::Weather){meteo::city.clear();meteo::current={};meteo::load();if(!screen::second)meteo::update(dock);}
    previousActive=nullptr;closePeek();hideTip(true);fitDesktop();updateWindows();redraw();
}
// A further monitor gets something of its own, or goes back to what all have.
void switchOwn(unsigned key,int kind){
    if(!screen::setOwn(key,kind,!(screen::own(key)>>kind&1))){warn(ru(L"Настройки не удалось сохранить."));return;}
    screen::tell(screen::Settings);if(key==screen::key()){stale|=screen::Settings;SetTimer(dock,21,1,nullptr);}
    redraw();
}
void hear(int word,int index){
    if(word>0&&word<=screen::Files){stale|=word;SetTimer(dock,21,150,nullptr);}
    if((word==screen::ClockOn||word==screen::ClockOff)&&showingClock!=(word==screen::ClockOn)&&!(full&&word==screen::ClockOn)){heard=true;clockMode(word==screen::ClockOn);heard=false;}
    if(word==screen::OpenMenu&&motion::now()-launcherClosed>400)showLauncher(); // the same press may have closed it just now
    if(screen::second)return;
    if(word==screen::OpenNotes){openNote(index);screen::bring(notes::window.w);}
    if(word==screen::Restart)reopen=true;
}
LRESULT CALLBACK overlayProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    if(!ready||w==menuOwner)return DefWindowProcW(w,msg,a,b);
    if(msg==WM_MOUSEMOVE)followLight();
    if(w==playerWindow)return playerProc(w,msg,a,b);
    if(w==soundWindow)return soundProc(w,msg,a,b);
    if(w==startPanel)return launcherProc(w,msg,a,b);
    if(w==island)return islandProc(w,msg,a,b);
    if(w==arrangeWindow)return arrangeProc(w,msg,a,b);
    if(w&&(w==helloBack||w==helloFront))return helloProc(w,msg,a,b);
    if(w==glanceWindow){
        if(msg==WM_APP+33&&glanceLayer.wanted){drawGlance();return 0;}
        if(msg==WM_LBUTTONUP){closeGlance();return 0;}
        return DefWindowProcW(w,msg,a,b);
    }
    if((msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN)&&capsule.open){
        capsule.unfold(false);motion::frames.request();
    }
    if(w==popup)return quickProc(w,msg,a,b);
    if((msg==WM_LBUTTONDOWN&&w!=bar)||msg==WM_RBUTTONDOWN)closeQuick();
    if(msg==shellRestart&&shellRestart&&w==dock){
        if(traybox::called.exchange(0))return 0; // it was our own call to the other programs
        notify();setWallpaper();fitDesktop();updateWindows();return 0;
    }
    if(w==clockWindow){
        if(msg==WM_CLOSE||msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN||msg==WM_KEYDOWN){
            clockMode(false);return 0;
        }
        if(msg==WM_ACTIVATEAPP&&!a&&showingClock&&!locked)PostMessageW(w,WM_CLOSE,0,0);
        return DefWindowProcW(w,msg,a,b);
    }
    if(w==powerWindow){
        if(!powerLayer.wanted)return DefWindowProcW(w,msg,a,b);
        float k=min(sw/1200.f,sh/800.f);
        int id=msg==WM_MOUSELEAVE?-1:PowerRow::hit(coordX(b)/k,coordY(b)/k);
        if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
            if(msg==WM_MOUSEMOVE)hoverWatch(w);
            if(id!=powerRow.hot){powerRow.hot=id;drawPower();}
            return 0;
        }
        if(msg==WM_LBUTTONUP&&id>=0){if(id==Launcher::Lock)LockWorkStation();else powerAction(id);return 0;}
        return DefWindowProcW(w,msg,a,b);
    }
    if(w==bar){
        if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
            int now=msg==WM_MOUSELEAVE?-1:barHit(coordX(b)/scale,coordY(b)/scale);
            if(now!=barHover){
                double t=motion::now();
                if(barHover>=0)barGlow[barHover].aim(t,0,motion::options.desktop?165:0);
                if(now>=0)barGlow[now].aim(t,1,motion::options.desktop?105:0);
                barHover=now;barMoving=true;motion::frames.request();
            }
            if(msg==WM_MOUSEMOVE)hoverWatch(w);
            return 0;
        }
        if(msg==WM_LBUTTONUP){barAction(barHit(coordX(b)/scale,coordY(b)/scale));return 0;}
        if(msg==WM_RBUTTONUP){dropdown(-1);return 0;}
    }
    for(int i=0;i<WidgetKinds;i++)if(w==widgets[i]){
        if(msg==WM_LBUTTONDOWN||(msg==WM_MOUSEMOVE&&widgetDrag.index==i)){
            dragWidget(w,i,msg,b);return 0;
        }
        if(msg==WM_CAPTURECHANGED&&widgetDrag.index==i){finishDragging(w);return 0;}
        if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
            bool over=msg==WM_MOUSEMOVE;
            if(cards[i].raise.to!=float(over)){cards[i].lift(over);calmCards();}
            if(over)hoverWatch(w);
            return 0;
        }
        if(msg==WM_LBUTTONUP){
            if(widgetDrag.index!=i)return 0;
            bool wasMoved=widgetDrag.moved;
            if(wasMoved&&arranging)plan.changed=true;
            finishDragging(w);
            if(wasMoved||arranging)return 0;
            float s=widgetScale*widgetGrow(i);cardClick(i,coordX(b)/s-12,coordY(b)/s-12);
            return 0;
        }
        if(msg==WM_RBUTTONUP){if(!arranging)cardMenu(i);return 0;}
        if(msg==WM_MOUSEWHEEL){if(inStack(i))turnStack(GET_WHEEL_DELTA_WPARAM(a)<0?1:-1);return 0;}
    }
    if(w!=dock)return DefWindowProcW(w,msg,a,b);
    switch(msg){
    case WM_TIMER:
        if(a==6){
            if(GetCapture()==soundWindow){SetTimer(dock,6,300,nullptr);return 0;}
            KillTimer(dock,6);
            soundLayer.aim(false,motion::options.desktop?180:0);soundLayer.present(motion::now());return 0;
        }
        if(a==7&&capsule.song.playing&&!showingClock&&(full?prefs.islandFull:prefs.panel||prefs.solo)&&
           (capsule.nowPlaying()||(capsule.player&&capsule.open))){
            capsule.changed=true;paintCapsule(motion::now());return 0;
        }
        if(a==8){KillTimer(dock,8);updateWindows();return 0;}
        if(a==10){showDesktop.watch();return 0;}
        if(a==12){swapStart();return 0;}
        if(a==11){
            KillTimer(dock,11);
            if(!capsule.open&&capsule.hot==0&&islandLayer.wanted)openTimer(!capsule.timer.finished,false);
            return 0;
        }
        if(a==9){
            POINT p{};
            if(capsule.open&&screen::pointer(&p)&&capsule.around((p.x-sw/2)/scale,p.y/scale))return 0; // look again
            KillTimer(dock,9);
            if(capsule.open&&GetForegroundWindow()!=island){capsule.unfold(false);motion::frames.request();}
            return 0;
        }
        if(a==14){
            if(deck.open&&deck.strip&&(GetAsyncKeyState(VK_MENU)&0x8000))return 0;
            KillTimer(dock,14);if(deck.open&&deck.strip)deck.take(deck.chosen);
            return 0;
        }
        if(a==13){
            // Moving from the icon to its windows crosses a small gap.
            static int out=0;POINT p{};screen::pointer(&p);
            int j=layout.hit(float(p.x-layout.x),float(p.y-layout.y));
            out=peek.has(p)||(j>=0&&order[j]==peek.item)?0:out+1;
            if(out>4||peek.item<0){out=0;closePeek();}
            return 0;
        }
        if(a==5){
            senseKeys();
            revealDock();revealBar(motion::now());watchCorners();followLight();
            // Look at the pointer often only while something is waiting for it to leave.
            int rate=(full||gameAway)&&prefs.on[GameMode]&&!launcherLayer.wanted&&!islandLayer.wanted&&!barLayer.wanted?200:(barLayer.wanted&&!deskFront)||(prefs.autoHide&&dockLayer.wanted)?15:48;
            if(rate!=pollRate)SetTimer(dock,5,pollRate=rate,nullptr);
        }
        if(a==2){
            KillTimer(dock,2);
            int j=layout.hover;
            if(prefs.on[DockPeek]&&j>=0&&j<int(order.size())&&order[j]>=0&&!itemWindows[order[j]].empty()&&
               !full&&!showingClock&&dockLayer.wanted&&dragIndex<0&&!menuOpen)showPeek(j);
            showTip();
        }
        if(a==15)lookUnder();
        if(a==17){
            int code=meteo::city.empty()?-1:meteo::current.code;
            wallpaper::drift((code>=71&&code<=77)||code==85||code==86?1:code>=51&&code<=99?2:0);
        }
        if(a==18){KillTimer(dock,18);PlaySoundW(nullptr,nullptr,0);} // nobody has come to the alarm
        if(a==19){KillTimer(dock,19);emojiPanel();}
        if(a==20){
            // Once a second, right after the second has changed.
            SYSTEMTIME now;GetLocalTime(&now);SetTimer(dock,20,1005-now.wMilliseconds,nullptr);
            today.wSecond=now.wSecond;paintCard(ClockW);
        }
        if(a==21)reread();
        if(a==16)tookUnder();
        if(a==22){KillTimer(dock,22);prefs.save();}
        if(a==3)tick();
        if(a==4){KillTimer(dock,4);hidePlayer(true);closeQuick(true);closeLauncher(true);endArrange(false);setWallpaper();fitDesktop();updateWindows();if(showingClock)clockPaint();if(!screen::second)copies.sync(prefs.on[AllScreens]);}
        return 0;
    case WM_MOUSEMOVE:{
        int j=layout.hit(coordX(b),coordY(b));
        if(dragIndex>=0&&dragIndex<leftEnd()&&j>=0&&j<leftEnd()&&j!=dragIndex&&(a&MK_LBUTTON)){
            layout.moved(dragIndex,j);
            int item=order[dragIndex];
            if(j>dragIndex)move(order.begin()+dragIndex+1,order.begin()+j+1,order.begin()+dragIndex);
            else move_backward(order.begin()+j,order.begin()+dragIndex,order.begin()+dragIndex+1);
            order[j]=item;dragIndex=j;layout.pressed=j;didDrag=true;moveDock();
        }
        pointDock(j,prefs.side?coordY(b):coordX(b));hoverWatch(w);return 0;}
    case WM_MOUSELEAVE:pointDock(-1);return 0;
    case WM_LBUTTONDOWN:
        dragIndex=layout.hit(coordX(b),coordY(b));didDrag=false;
        if(dragIndex>=0){hideTip();closePeek();layout.pressed=dragIndex;moveDock();SetCapture(w);}
        return 0;
    case WM_CAPTURECHANGED:
        if(didDrag)saveOrder(prefs.dockSet);
        didDrag=false;dragIndex=layout.pressed=-1;moveDock();return 0;
    case WM_LBUTTONUP:{
        int j=layout.hit(coordX(b),coordY(b));
        bool launch=j>=0&&j==dragIndex&&!didDrag;
        if(didDrag)saveOrder(prefs.dockSet);
        dragIndex=layout.pressed=-1;didDrag=false;moveDock();
        if(GetCapture()==w)ReleaseCapture();
        if(launch)launchItem(order[j]);
        return 0;}
    case WM_RBUTTONUP:
        hideTip();closePeek();
        if(int j=layout.hit(coordX(b),coordY(b));j>=0)itemMenu(j);else dropdown(-1);
        return 0;
    case WM_MOUSEWHEEL:{
        POINT p{GET_X_LPARAM(b)-screen::here.x,GET_Y_LPARAM(b)-screen::here.y};int j=layout.hit(float(p.x-layout.x),float(p.y-layout.y));
        if(prefs.on[DockWheel]&&j>=0){hideTip();closePeek();turnWindows(order[j],GET_WHEEL_DELTA_WPARAM(a));}
        return 0;}
    case WM_DROPFILES:dropFiles(HDROP(a));return 0;
    case WM_APP+40:paintDock();return 0;
    case WM_APP+41:
        // The brightness is known now. The panel grows when it was opened without it.
        if(quickLayer.wanted&&!quick.search&&quick.page==Quick::Centre&&quick.carried<0&&quick.light!=brightness.level){
            bool grown=quick.light<0||brightness.level<0;quick.light=brightness.level;
            if(grown)placeQuick();
            drawQuick();
        }
        return 0;
    case WM_POWERBROADCAST:
        motion::frames.power();capsule.power(motion::now());paintCard(BatteryW);motion::frames.request();return TRUE;
    case WM_APP+50:
        if(quickLayer.wanted&&!quick.search&&quick.page==Quick::Tray){
            const auto old=quick.trayItems.size();quick.trayItems=traybox::shown();
            if(old!=quick.trayItems.size())placeQuick();
            drawQuick();
        }
        return 0;
    case WM_APP+42:rates::receive();paintCard(MoneyW);return 0;
    case WM_APP+1:if(b==WM_LBUTTONUP)showSpace(Appearance);if(b==WM_RBUTTONUP)dropdown(0);return 0;
    case WM_APP+2:closeQuick(true);if(showingClock)clockMode(false);showSpace(Appearance);return 0;
    case WM_APP+3:return 1;
    case WM_APP+4:updateWindows();watchSpace();return 0;
    case WM_HOTKEY:if(a==1)spacePressed();if(a==2)closeGlance();if(a>=3)hotKey(int(a));return 0;
    case WM_APP+34:startChanged(a!=0);return 0;
    case WM_APP+38:winTapped();return 0;
    case WM_APP+24:{
        Track song;
        if(transport::read(song)){
            capsule.setTrack(move(song));if(playerLayer.wanted)drawPlayer();
            if(quickLayer.wanted&&!quick.search&&quick.page==Quick::Centre)drawQuick();
            if(barTrack!=capsule.song.active()){barTrack=!barTrack;paintBar();}
            if(capsule.song.playing)SetTimer(dock,7,motion::options.desktop?33:900,nullptr);
            else KillTimer(dock,7);
            paintCard(PlayerW);motion::frames.request();
        }
        return 0;}
    case WM_APP+47:{unique_ptr<Call> c(reinterpret_cast<Call*>(b));if(c)ring(c->title,c->text,c->alarm);return 0;}
    case WM_APP+48:{
        unique_ptr<wstring> text(reinterpret_cast<wstring*>(b));
        if(!a)warn(ru(L"Windows не смогла прочитать текст. Проверьте, что в параметрах языка есть распознавание текста."));
        else if(!text||text->empty())announce(ru(L"Текста здесь нет"),0xe8d2,0xffaa39);
        else copyText(*text);
        return 0;}
    case WM_APP+49:
        barRecord.clear();paintBar();
        if(a)announce(ru(L"Запись сохранена: ")+fileName(recorder::state.path),0xe73e,0x76deaa);
        else warn(ru(L"Запись не получилась. Проверьте микрофон, место на диске и видеокодек Windows."));
        return 0;
    case WM_APP+25:showVolume(min(10000u,unsigned(a))/10000.f,b!=0);return 0;
    case WM_APP+7:
        meteo::receive();
        if(meteo::current.missing&&!prefs.asked)meteo::locate(dock);
        meteo::update(dock);paintWidgets();redraw();return 0;
    case WM_APP+36:located(a!=0);return 0;
    case WM_APP+37:
        if(meteo::receiveSearch(int(a),b!=0)){auto p=meteo::found[0];takePlace(p,false);}
        redraw();return 0;
    case WM_WTSSESSION_CHANGE:
        if(a==WTS_SESSION_LOCK){locked=true;if(prefs.lockScreen&&!full)clockMode(true);}
        if(a==WTS_SESSION_UNLOCK){
            locked=false;
            if(showingClock){clockPaint();SetForegroundWindow(clockWindow);}
        }
        return 0;
    case screen::message:hear(int(a),int(b));return 0;
    case WM_DPICHANGED:if(screen::second)return 0; // our windows come here from the primary monitor, one by one. The place itself is fixed
        [[fallthrough]];
    case WM_DISPLAYCHANGE:endHello(true);SetTimer(dock,4,300,nullptr);return 0;
    case WM_CLOSE:if(screen::second)reopen=true;else SetEvent(stopEvent);return 0; // the main process lets the copy go
    }
    return DefWindowProcW(w,msg,a,b);
}
void CALLBACK activated(HWINEVENTHOOK,DWORD,HWND,LONG,LONG,DWORD,DWORD){
    if(ready)PostMessageW(dock,WM_APP+4,0,0);
}
// Owned layers always stay above their owner, so the bar can never cover the capsule.
HWND layer(const wchar_t* name,bool top,bool passive,bool primary,HWND owner){
    auto flags=WS_EX_TOOLWINDOW|WS_EX_LAYERED|(passive?WS_EX_NOACTIVATE:0)|(top?WS_EX_TOPMOST:0);
    return CreateWindowExW(flags,primary?screen::second?screen::helper:cls:L"MacDesktop.Overlay",name,WS_POPUP,
        0,0,1,1,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
}
// Dark popup menus. Undocumented uxtheme exports, so do without them when they are missing.
void menuTheme(){
    auto lib=LoadLibraryExW(L"uxtheme.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(!lib)return;
    auto mode=reinterpret_cast<int(WINAPI*)(int)>(reinterpret_cast<void*>(GetProcAddress(lib,MAKEINTRESOURCEA(135))));
    auto flush=reinterpret_cast<void(WINAPI*)()>(reinterpret_cast<void*>(GetProcAddress(lib,MAKEINTRESOURCEA(136))));
    if(mode&&flush){mode(prefs.dark?2:3);flush();}
}
} // namespace

// The guard starts the main process. That one starts the others with the place of a monitor: x y width height dpi.
int ui(DWORD pid,const wchar_t* place){
    HANDLE parent=OpenProcess(SYNCHRONIZE,FALSE,pid);if(!parent)return 2;
    wstring one=L"Local\\MacDesktop.UI.01";
#ifdef LOCAL_TEST
    one+=to_wstring(pid); // the user's own MacDesktop may be running beside the test
#endif
    if(auto& p=screen::here;place&&*place){
        if(swscanf(place,L"%d %d %d %d %d",&p.x,&p.y,&p.w,&p.h,&p.dpi)!=5||p.w<1||p.h<1||p.dpi<48||p.dpi>960)return 6;
        screen::second=true;one=L"Local\\MacDesktop.Screen";for(int n:{p.x,p.y,p.w,p.h,p.dpi})one+=L"."+to_wstring(n);
    }
    auto lock=CreateMutexW(nullptr,FALSE,one.c_str());
    // The process before us on this monitor may still be closing.
    if(!lock||WaitForSingleObject(lock,screen::second?4000:0)==WAIT_TIMEOUT)return 3;
    CoInitialize(nullptr);startGraphics();GetLocalTime(&today);
    prefs.load();
    if(!exists(dockFile(prefs.dockSet))){
        prefs.dockSet=0;if(exists(dockFile(0)))loadOrder();else{freshOrder();saveOrder();}
    }else loadOrder(prefs.dockSet);
    planner.load();tags.load();usage.load();launcher.loadGroups();spaceUI.unpack=openPacked;meteo::load();spaceUI.init();transfer.start(spaceUI.folders[2]);loadLogo();
    wchar_t user[257]{};DWORD size=257;GetUserNameW(user,&size);username=user;
    shellRestart=RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=overlayProc;
    wc.lpszClassName=screen::second?screen::helper:cls;wc.hCursor=LoadCursorW(nullptr,IDC_HAND);RegisterClassW(&wc);
    wc.lpszClassName=L"MacDesktop.Overlay";RegisterClassW(&wc);
    dock=layer(L"MacDesktop Dock",true,true,true);
    bar=layer(L"MacDesktop Panel");

    tip=layer(L"MacDesktop Label");SetWindowLongPtrW(tip,GWL_EXSTYLE,GetWindowLongPtrW(tip,GWL_EXSTYLE)|WS_EX_TRANSPARENT);
    clockWindow=layer(L"MacDesktop Screensaver",true,false);
    popup=layer(L"MacDesktop Quick",true,false,false,bar);
    island=layer(L"MacDesktop Timer",true,true,false,bar);
    soundWindow=layer(L"MacDesktop Volume",true,true,false,bar);
    startPanel=layer(L"MacDesktop Start",true,false,false,bar);
    powerWindow=layer(L"MacDesktop Power",true,true,false,clockWindow);
    menuOwner=layer(L"MacDesktop Menu",true,false);
    arrangeWindow=layer(L"MacDesktop Arrange",true,false);
    glanceWindow=layer(L"MacDesktop Glance");
    wc.lpfnWndProc=workspaceProc;wc.lpszClassName=L"MacDesktop.Settings";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.style=CS_DBLCLKS;wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(10));RegisterClassW(&wc);
    sw=screen::width();sh=screen::height();
    float k=min({screen::dpi()/96.f,sw/1080.f,sh/850.f});
    int width=round(1076*k),height=round(680*k);
    settings=CreateWindowW(wc.lpszClassName,ru(L"MacDesktop — Настройки"),WS_OVERLAPPEDWINDOW,
        screen::here.x+(sw-width)/2,screen::here.y+(sh-height)/2-12,width,height,nullptr,nullptr,wc.hInstance,nullptr);
    spaceUI.listing.notify=settings;
    spaceUI.albums.thumbs.s->notify=settings;spaceUI.albums.thumbs.s->message=WM_APP+31;
    spaceUI.wallThumbs.s->notify=settings;spaceUI.wallThumbs.s->message=WM_APP+31;
    launcher.icons.s->notify=startPanel;launcher.icons.s->message=WM_APP+33;
    dockPics.s->notify=dock;dockPics.s->message=WM_APP+40;DragAcceptFiles(dock,TRUE);
    if(!powerWindow||!startPanel||!dock||!settings||!popup||!island||!soundWindow||!bar||!clockWindow||!menuOwner)return 4;
    fold.overlay=layer(L"MacDesktop Motion");
    if(fold.overlay)SetWindowLongPtrW(fold.overlay,GWL_EXSTYLE,GetWindowLongPtrW(fold.overlay,GWL_EXSTYLE)|WS_EX_TRANSPARENT);
    motion::frames.init();
    if(!motion::frames.timer||!fold.overlay)return 5;
    ready=true;sunMap=sunLight;screen::self=dock;
    menu::frame=frame;
    warning=[](const wchar_t* text){
        if(menu::Modal::open)MessageBoxW(nullptr,text,L"MacDesktop",MB_OK|MB_ICONWARNING|MB_TOPMOST);
        else menu::ask(nullptr,L"MacDesktop",text,{ru(L"Понятно")},0xe7ba);
    };
    WTSRegisterSessionNotification(dock,NOTIFY_FOR_THIS_SESSION);
    if(songWanted())transport::start(dock);
    feedCards();
    audioDevice.attach(dock,motion::now());
    capsule.power(motion::now());theme();notify();setWallpaper();fitDesktop(true);updateWindows();
    if(!prefs.greeted)startHello(); // also once for those who had the program before it could greet
    startWeather();syncTray();
    SetTimer(dock,3,400,nullptr);
    if(!screen::second){startWatch.attach(dock);syncWin();copies.sync(prefs.on[AllScreens]);}
    launcher.refresh(startPanel,WM_APP+35);
    auto hook=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,nullptr,activated,0,0,WINEVENT_OUTOFCONTEXT);
    HANDLE handles[]={stopEvent,parent,motion::frames.timer};MSG msg;
    DWORD reason;
    for(;;){
        reason=MsgWaitForMultipleObjectsEx(3,handles,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(reason==WAIT_OBJECT_0||reason==WAIT_OBJECT_0+1||reason==WAIT_FAILED)break;
        if(reason==WAIT_OBJECT_0+2)frame();
        for(int i=0;i<96&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);i++){
            if(notes::window.keys(msg))continue;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(reopen)break;
    }
    copies.end();screen::self=nullptr;
    if(calc::window.w)DestroyWindow(calc::window.w);
    if(notes::window.w){
        if(!notes::window.save())logEvent(notes::window.book.save(true)?"notes recovery copy written":"notes save failed");
        DestroyWindow(notes::window.w);
    }
    recorder::close();mixer.clear();if(awake)keepAwake(false);
    traybox::sync(false,nullptr,0);walls::player.halt();
    winKey.sync(false,nullptr,0);ready=false;closePeek();deck.hide();places.release();
    for(HWND w:{deck.w,shade.w})if(w)DestroyWindow(w);
    transfer.stop();privacy.stop();warning=nullptr;menu::frame=nullptr;WTSUnRegisterSessionNotification(dock);wallpaper::hide();transport::stop();audioDevice.clear();spaceUI.listing.cancel();UnhookWinEvent(hook);startWatch.detach();taskbar(false);
    Shell_NotifyIconW(NIM_DELETE,&tray);motion::frames.stop();fold.clear();transition.finish();workImage.reset();
    for(auto* layer:{&dockLayer,&soundLayer,&islandLayer,&quickLayer,&launcherLayer,&tipLayer,&powerLayer,&arrangeLayer,&clockLayer,&barLayer,&glanceLayer,&helloWord,&helloWall})*layer={};
    for(auto& card:cards)card={};
    DestroyWindow(fold.overlay);
    for(auto w:{settings,island,soundWindow,popup,startPanel,menuOwner,arrangeWindow,powerWindow,clockWindow,bar,tip,glanceWindow,playerWindow,helloFront,helloBack})if(w)DestroyWindow(w);
    for(auto w:widgets)if(w)DestroyWindow(w);
    DestroyWindow(dock);
    stopGraphics();CoUninitialize();
    if(reason==WAIT_OBJECT_0+1&&!screen::second&&!exists(stopFile)&&WaitForSingleObject(stopEvent,500)==WAIT_TIMEOUT){
        ReleaseMutex(lock);CloseHandle(lock);
        if(auto h=launch(installed()?guard:exe,L"/recover"))CloseHandle(h);
    }
    return reopen?reopenCode:0;
}
