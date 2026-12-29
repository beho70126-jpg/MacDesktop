#pragma once
#include "transport.h"
static wstring durationLabel(double t){
    int sec=max(0,int(t));
    return (sec>=3600?to_wstring(sec/3600)+L":"+two((sec/60)%60):to_wstring(sec/60))+L":"+two(sec%60);
}
// Monotonic milliseconds. Drawing cadence never determines the timer's duration.
struct Countdown {
    double until=0,left=0,length=0;
    bool paused=false,finished=false;
    bool active()const{return length>0;}
    bool update(double now){
        if(!active()||paused||finished)return false;
        left=max(0.,until-now);
        if(left>0)return false;
        finished=true;
        return true;
    }
    void add(int minutes,double now){
        update(now);
        if(finished)*this={};
        double amount=min(minutes*60000.,5999000.-left);
        left+=amount;length+=amount;until=now+left;
    }
    void toggle(double now){
        update(now);
        if(!active()||finished)return;
        paused=!paused;
        if(!paused)until=now+left;
    }
    int seconds()const{return int(ceil(left/1000.));}
    wstring text()const{return two(seconds()/60)+L":"+two(seconds()%60);}
};
struct Stopwatch {
    double from=0,kept=0;
    bool on=false;
    bool active()const{return on||kept>0;}
    double ms(double now)const{return kept+(on?max(0.,now-from):0);}
    void toggle(double now){if(on)kept=ms(now);from=now;on=!on;}
};
struct Capsule {
    static constexpr float width=700,height=236;
    static constexpr float dashW=640,timerW=368,bodyH=156,dashH=184;
    enum {ShowTimer=102,ShowDash=103,Side=104,More=105,Turn=106,Laps=107,LapToggle=108,LapReset=109,ShowFull=110,Loud=111,Mute=112};
    float loud=-1;   // the volume of the computer, -1: there is nothing to play on
    bool mute=false;
    static constexpr int mostTimers=4;
    vector<Countdown> others; // timers that run next to the one on show
    Stopwatch lap;
    bool adding=false,laps=false; // the panel: choosing one more timer, showing the stopwatch
    bool rang=false;              // a timer has just finished, for the sound
    double clock=0;               // the moment of the last look
    float levels[6]{};            // how loud it has just been, the newest last
    bool heard=false;
    Color coverTone=0;
    // The most colourful part of the cover. Dark and grey pixels hardly count.
    static Color toneOf(const vector<BYTE>& px){
        double r=0,g=0,b=0,sum=0;
        for(size_t i=0;i+3<px.size();i+=4*7){
            int hi=max({px[i],px[i+1],px[i+2]}),lo=min({px[i],px[i+1],px[i+2]});
            double w=double(hi-lo)*(hi-lo)*hi+1;
            b+=px[i]*w;g+=px[i+1]*w;r+=px[i+2]*w;sum+=w;
        }
        if(!sum)return 0;
        r/=sum;g/=sum;b/=sum;
        double k=230/max({r,g,b,1.}); // bright enough to be seen on black
        auto part=[k](double v){return unsigned(min(255.,v*k));};
        return part(r)<<16|part(g)<<8|part(b);
    }
    Color musicTone(Color usual)const{return prefs.on[CoverTone]&&coverTone?coverTone:usual;}
    void hear(float peak){
        for(int i=0;i<5;i++)levels[i]=levels[i+1];
        levels[5]=clamp(peak,0.f,1.f);heard=true;
    }
    wstring lapText(bool tenths)const{
        double t=lap.ms(clock);
        wstring s=t>=3600000?durationLabel(t/1000):two(int(t/60000))+L":"+two(int(t/1000)%60);
        return tenths?s+point()+to_wstring(int(t/100)%10):s;
    }
    static constexpr Color gold=0xffaa39,mint=0x63e2ac;
    Countdown timer;
    Track song;
    bool player=false,demoArt=false;
    double beat=0;
    void setTrack(Track t){
        if(song.source!=t.source||song.title!=t.title){buttons.clear();pressed=-1;}
        bool same=song.art==t.art;
        song=move(t);fitSong();changed=true;
        if(!same)coverTone=song.art&&song.art->size()==128*128*4?toneOf(*song.art):0;
    }
    bool counting()const{return timer.active()||lap.active();}
    bool nowPlaying()const{return song.active()&&prefs.capsule!=2&&!counting();}
    // The small circle next to the resting capsule: music during a countdown, otherwise the weather.
    enum Circle {NoCircle,MusicCircle,WeatherCircle,SpeedCircle};
    Circle circle()const{
        if(room<84||right-target()/2<44)return NoCircle;
        if(prefs.on[NetSpeed]&&net.shown()&&right-target()/2>=100)return SpeedCircle;
        if(!prefs.satellite||prefs.capsule==2)return NoCircle;
        if(counting())return song.active()?MusicCircle:NoCircle;
        return !prefs.capsule&&!meteo::city.empty()&&meteo::current.code>=0?WeatherCircle:NoCircle;
    }
    wstring measured;
    float titleW=0,artistW=0;
    void fitSong(){
        if(measured==song.title+L"\n"+song.artist)return;
        measured=song.title+L"\n"+song.artist;
        titleW=min(170.f,Canvas::textWidth(song.title,12,550)+3);
        artistW=song.artist.empty()?0:min(104.f,Canvas::textWidth(L"–  "+song.artist,12,450)+3);
    }
    void artwork(Canvas& c,Box b,float radius){
        c.clipped(b,radius,[&]{
            if(auto& px=b.w>140&&song.large?song.large:song.art;px&&!px->empty()){
                const UINT n=lround(sqrt(px->size()/4.));
                ID2D1Bitmap* image=nullptr;
                auto format=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
                if(SUCCEEDED(c.rt->CreateBitmap({n,n},px->data(),n*4,format,&image))){
                    c.rt->DrawBitmap(image,b.rect());drop(image);return;
                }
            }
            if(demoArt)c.photo(b,6);
            else{
                c.grad(b,0,0xff747b,0x9d2451,1,1,true);
                c.sym(0xe8d6,b,b.w>30?26:11,white);
            }
        });
    }
    void meter(Canvas& c,float x,float y,Color tone){
        for(int j=0;j<6;j++){
            float pulse=heard&&song.playing&&motion::options.desktop?min(1.f,levels[j]*1.35f):song.playing&&motion::options.desktop?.5f+.5f*sinf(float(fmod(beat,6283.)*.012)+j*4.2f):.2f;
            float h=2+pulse*(j==2||j==3?7:4);
            c.line(x+3.5f*j,y-h,x+3.5f*j,y+h,1.85,tone);
        }
    }
    bool open=false,over=false,changed=true;
    int hot=-1,pressed=-1,lastSeconds=-1,charge=-1;
    float room=0,right=0; // free width around the middle, and to the right of it
    motion::Spring span,expand,wide,apart; // apart: how far the second circle has come off, 0 inside the capsule
    Circle shown=NoCircle;
    double prev=0,expires=0;
    wstring notice;
    wchar_t symbol=0;
    Color tint=gold;
    vector<pair<Box,int>> buttons;
    void report(wstring message,wchar_t glyph,Color color,double t){
        notice=move(message);symbol=glyph;tint=color;expires=t+1800;changed=true;
    }
    void power(double t){
        SYSTEM_POWER_STATUS status{};
        if(!GetSystemPowerStatus(&status)||status.BatteryFlag==128||status.ACLineStatus>1)return;
        int ac=status.ACLineStatus;
        int percent=status.BatteryLifePercent;
        wstring full=percent<=100?L"   "+to_wstring(percent)+L" %":L"";
        if(charge>=0&&charge!=ac)report((ac?ru(L"Заряжается"):ru(L"От батареи"))+full,ac?0xe945:0xe850,ac?0x53e795:gold,t);
        charge=ac;
        if(!ac&&percent<=20&&level>20)report(ru(L"Низкий заряд   ")+to_wstring(percent)+L" %",0xe851,0xff5b55,t);
        level=percent;
    }
    int level=0;
    void measure(float logicalWidth){
        float gap=logicalWidth/2;right=gap;
        for(auto& [b,id]:barAreas){
            float mid=logicalWidth/2;
            if(b.x>=mid)right=min(right,b.x-mid-(prefs.bar==3?8:0));
            gap=min(gap,max({b.x-mid,mid-b.x-b.w,0.f}));
        }
        room=max(0.f,2*gap-(prefs.bar==3?32:12)); // separate pills reach beyond their buttons
        changed=true;
    }
    void poll(double t){
        clock=t;
        if(!notice.empty()&&t>=expires){notice.clear();changed=true;}
        auto done=[&]{notice.clear();buttons.clear();pressed=-1;changed=rang=true;adding=false;};
        if(timer.update(t))done();
        for(auto& o:others)if(o.update(t)){done();if(!timer.finished)swap(timer,o);}
        erase_if(others,[](auto& o){return !o.active();});
        int seconds=timer.active()?timer.seconds():lap.active()?int(lap.ms(t)/1000):0;
        if(seconds!=lastSeconds){lastSeconds=seconds;changed=true;}
        if(transfer.shown()!=moving||(moving&&transfer.size!=movedSize)){moving=transfer.shown();movedSize=transfer.size;changed=true;}
    }
    bool moving=false;      // a download is on show
    uint64_t movedSize=0;
    // The next timer takes the place of the one that was dismissed.
    void promote(){
        if(timer.active()||others.empty())return;
        auto next=min_element(others.begin(),others.end(),[](auto& a,auto& b){return a.left<b.left;});
        timer=*next;others.erase(next);
    }
    bool visible()const{
        return open||counting()||nowPlaying()||(prefs.capsule!=2&&room>=84&&(!prefs.capsule||!notice.empty()));
    }
    void unfold(bool value){
        if(open==value)return;
        open=value;hot=pressed=-1;buttons.clear();over=adding=false;changed=true;
        if(value&&!player)laps=lap.active()&&!timer.active();
    }
    void action(int id,double t){
        clock=t;
        if(id==0){if(open&&timer.finished){timer={};promote();}unfold(!open);}
        else if(id==ShowTimer||id==ShowDash){player=id==ShowDash;laps=!player&&lap.active()&&!timer.active();hot=pressed=-1;buttons.clear();}
        else if(id==100)timer.toggle(t);
        else if(id==101){timer={};promote();buttons.clear();hot=-1;}
        else if(id==More){adding=!adding;buttons.clear();}
        else if(id==Turn&&!others.empty()){others.push_back(timer);timer=others.front();others.erase(others.begin());}
        else if(id==Laps){laps=!laps;adding=false;buttons.clear();hot=-1;}
        else if(id==LapToggle)lap.toggle(t);
        else if(id==LapReset)lap={};
        else if(id>0&&id<=25){
            if(adding&&timer.active()&&!timer.finished){others.push_back(timer);timer={};}
            notice.clear();timer.add(id,t);unfold(false);
        }
        changed=true;
    }
    int hit(float x,float y)const{
        for(auto it=buttons.rbegin();it!=buttons.rend();++it)if(it->first.has(x,y))return it->second;
        return -1;
    }
    // A slip of a few pixels past the edge of the open panel is not leaving it. dx is from the middle.
    bool around(float dx,float y)const{
        return abs(dx)<(player?dashW:timerW)/2+12&&y<(player?dashH:bodyH)+12+(room<84?barHeight()+1:0);
    }
    // The volume at a place of the slider, or -1 when it is not on show.
    float loudAt(float x)const{
        for(auto& [b,id]:buttons)if(id==Loud)return clamp((x-b.x-6)/(b.w-12),0.f,1.f);
        return -1;
    }
    float target()const{
        float natural=(!notice.empty()&&!timer.finished)?clamp(74+notice.size()*7.4f,194.f,330.f):nowPlaying()?clamp(76+titleW+(artistW?artistW+6:0),150.f,330.f):timer.finished?150:counting()?112:moving?126:88;
        return min(room<84?194.f:room,natural+(over&&!open?26:0));
    }
    void snap(){
        span.snap(target());expand.snap(open);wide.snap(player?dashW:timerW);prev=0;
        shown=circle();apart.snap(shown&&!open);
    }
    bool advance(double t){
        float dt=prev?float(max(0.,t-prev)/motion::options.duration(1000)):.008f;
        prev=t;
        if(!motion::options.desktop||!span.value){snap();prev=t;return false;}
        bool moving=span.step(target(),min(.04f,dt),19,19); // a little past the goal and back, like a drop
        moving|=expand.step(float(open),min(.04f,dt),open?17:36,open?20:18); // closes faster than it opens
        if(expand.value<.05f)wide.snap(player?dashW:timerW);
        else moving|=wide.step(player?dashW:timerW,min(.04f,dt),22,18);
        const bool off=!open&&circle()!=NoCircle;if(off)shown=circle();
        moving|=apart.step(float(off),min(.04f,dt),13,15);
        return moving;
    }
    void ring(Canvas& c,float cx,float cy,float r,float progress,float pen,Color color){
        c.dot(cx,cy,r,color,.23,pen);
        if(progress>=.999f)c.dot(cx,cy,r,color,1,pen);
        else if(progress>0){
            c.path({cx,cy-r},[&](auto s){
                for(int j=1;j<=48;j++){
                    float angle=6.283185f*progress*j/48;
                    s->AddLine({cx+r*sinf(angle),cy-r*cosf(angle)});
                }
            },color,1,pen);
        }
    }
    // Everything at a glance: what is playing, this week and the timer.
    template<class Zone,class Command> void dashboard(Canvas& c,float a,Zone zone,Command command){
        const Color soft=0xb4b3bb;
        bool music=song.active();
        c.glow(74,74,78,70,musicTone(0xf2846b),(prefs.on[CoverTone]&&coverTone?.30f:.13f)*a);
        Box cover{22,26,104,104};
        if(music)artwork(c,cover,18);
        else{c.box(cover,18,white,.08f*a);c.sym(0xe8d6,cover,34,white,.5f*a);}
        if(music){zone(cover,ShowFull);if(hot==ShowFull){c.box(cover,18,0,.45f*a);c.sym(0xe740,cover,26,white,a);}}
        c.dot(120,124,13,0,a);c.dot(120,124,11.5f,0xfa3c55,a);c.sym(0xe8d6,{108,112,24,24},11,white,a);
        c.text(music?song.title:ru(L"Ничего не играет"),{144,24,170,26},16,white,650,0,a);
        c.text(!music?ru(L"Включите музыку или видео"):song.artist.empty()?ru(L"Медиаплеер"):song.artist,{144,47,190,22},13,soft,450,0,a);
        if(music)meter(c,316,37,musicTone(0xf6aca5));
        double at=song.elapsed(GetTickCount64());
        if(music&&song.duration>0){
            c.box({144,77,192,4},2,white,.2f*a);
            if(at>0)c.box({144,77,float(clamp(at/song.duration,0.,1.))*192,4},2,musicTone(white),.8f*a);
            c.text(durationLabel(at),{144,82,60,17},10.5f,soft,500,0,a);
            c.text(L"−"+durationLabel(max(0.,song.duration-at)),{276,82,60,17},10.5f,soft,500,2,a);
        }
        command(178,201,0xe892,music&&song.previous);
        command(240,202,music&&song.playing?0xe769:0xe768,music&&song.toggle);
        command(302,203,0xe893,music&&song.next);
        // The volume of the computer, under the music.
        if(loud>=0){
            const float v=mute?0:loud;const bool on=hot==Loud||pressed==Loud;
            zone({20,147,30,28},Mute);zone({48,147,258,28},Loud);
            c.sym(v<=0?0xe74f:v<.33f?0xe993:v<.67f?0xe994:0xe995,{20,147,30,28},17,white,(hot==Mute?1.f:.8f)*a);
            c.box({54,159,246,4},2,white,.2f*a);
            if(v>0)c.box({54,159,max(4.f,246*v),4},2,white,.85f*a);
            c.dot(54+246*v,161,on?8.f:6.f,white,a);
            c.text(to_wstring(lround(v*100)),{306,150,34,22},12,soft,550,2,a);
        }
        c.line(354,28,354,156,1,white,.12f*a);
        static const wchar_t* brief[]={L"",ru(L"Янв"),ru(L"Фев"),ru(L"Мар"),ru(L"Апр"),ru(L"Май"),ru(L"Июн"),ru(L"Июл"),ru(L"Авг"),ru(L"Сен"),ru(L"Окт"),ru(L"Ноя"),ru(L"Дек")};
        c.text(wstring(brief[today.wMonth]).substr(0,3),{370,41,58,38},24,white,700,0,a);
        for(int j=-2;j<=3;j++){
            SYSTEMTIME day{};FILETIME f{};
            SYSTEMTIME noon=today;noon.wHour=12;
            SystemTimeToFileTime(&noon,&f);
            ULARGE_INTEGER n{{f.dwLowDateTime,f.dwHighDateTime}};n.QuadPart+=int64_t(j)*864000000000LL;
            f={n.LowPart,n.HighPart};FileTimeToSystemTime(&f,&day);
            float x=425+(j+2)*22;
            bool weekend=day.wDayOfWeek==0||day.wDayOfWeek==6;
            c.text(days[day.wDayOfWeek],{x,39,22,15},9.5f,j?soft:0x3f9bff,600,1,a*(j?.7f:1));
            c.text(to_wstring(day.wDay),{x-2,53,26,24},j?13:18,j?(weekend?0xff8a84:white):0x3f9bff,j?550:750,1,a*(j?.75f:1));
        }
        c.text(clockText(),{370,84,96,38},28,white,600,0,a);
        if(!meteo::city.empty()&&meteo::current.code>=0){
            c.text(to_wstring(meteo::current.degree)+L"°",{462,84,86,22},17,white,600,2,a);
            c.text(meteo::city,{462,104,86,17},10.5f,soft,450,2,a);
        }
        c.text(dateText(),{370,122,180,22},13,soft,500,0,a);
        c.line(562,28,562,156,1,white,.12f*a);
        zone(Box{568,44,66,96},ShowTimer);
        bool active=timer.active();Color tone=timer.finished?0x63e2ac:gold;
        c.dot(601,82,27,white,(hot==ShowTimer?.20f:.10f)*a);
        if(active&&!timer.finished)ring(c,601,82,27,float(timer.left/timer.length),3,tone);
        c.sym(timer.finished?0xe73e:0xe916,{581,62,40,40},20,active?tone:white,a);
        c.text(timer.finished?ru(L"Готово"):active?timer.text():ru(L"Таймер"),{564,116,74,22},12.5f,active?tone:soft,600,1,a);
    }
    // The second circle. It comes off the end of the capsule like a drop and flows back into it.
    // Drawn before the capsule. Returns its place, empty when there is none.
    Box beside(Canvas& c,Box body,float corner,float fade){
        const float out=clamp(apart.value,0.f,1.1f);if(!shown||out<.02f||fade<=0)return {};
        const float d=barFlat()?26:body.h,cy=barFlat()?15:body.y+body.h/2,wide=shown==SpeedCircle?86:d,end=body.x+body.w;
        const Box b{motion::mix(end-wide,end+7,out),cy-d/2,wide,d};
        if(out<.9f){
            const float from=end-corner*.4f,to=b.x+d*.3f,mid=(from+to)/2,waist=motion::mix(d*.5f,-d*.32f,out/.9f);
            if(to>from)c.path({from,cy-body.h*.34f},[&](auto s){
                s->AddQuadraticBezier({{mid,cy-waist},{to,cy-d*.36f}});s->AddLine({to,cy+d*.36f});
                s->AddQuadraticBezier({{mid,cy+waist},{from,cy+body.h*.34f}});
            },0,fade);
        }
        c.box(b,d/2,0,fade);
        const float in=fade*motion::unit((out-.55f)/.4f);if(in<=0)return b;
        c.box({b.x+.5f,b.y+.5f,b.w-1,b.h-1},d/2-.5f,white,(hot==Side&&shown!=SpeedCircle?.5f:.16f)*in,1);
        if(shown==SpeedCircle){
            c.sym(0xe74b,{b.x+6,b.y,18,d},10,0x63e2ac,in);
            c.text(net.text()+ru(L" МБ/с"),{b.x+22,b.y-.5f,b.w-27,d},11.5f,white,600,1,in);
        }else if(shown==WeatherCircle)c.text(to_wstring(meteo::current.degree)+L"°",{b.x,cy-10,d+2,19},11,white,650,1,in);
        else if(in>.5f)artwork(c,{b.x+4,b.y+4,d-8,d-8},d/2-4);
        return b;
    }
    void draw(Canvas& c){
        buttons.clear();fitSong();
        float p=clamp(expand.value,0.f,1.075f);
        float base=clamp(span.value,80.f,room<84?215.f:room);
        float w=motion::mix(base,wide.value,p);
        const float tall=motion::mix(bodyH,dashH,motion::unit((wide.value-timerW)/(dashW-timerW)));
        float h=motion::mix(barFlat()?30:prefs.bar?32:24,tall,p);
        // Drawn out along the way like a drop: longer while it falls, flatter while it returns.
        if(const float pull=clamp(expand.velocity*.008f,-.07f,.07f);p>0){h*=1+pull;w*=1-pull*.4f;}
        // Hang from the screen edge like the notch of a MacBook. In the floating bar the
        // resting pill is detached and joins the edge while it opens.
        float gap=room<84?barHeight()+1:barFlat()?0:prefs.bar?barTop():barTop()+4;
        float join=room<84?0:barFlat()?1:motion::smooth(min(p*2.4f,1.f));
        float y=room<84?gap:gap*(1-join);
        h=min(h,height-4-y);
        float x=(width-w)*.5f;
        Box body{x,y,w,h};
        float corner=min(motion::mix(12,34,min(p,1.f)),h*.5f);
        float top=motion::mix(corner,-motion::mix(6,13,min(p,1.f)),join);
        const float fade=1-motion::smooth(p*3.5f);
        const Box side=beside(c,{x,y,w,h},corner,fade);
        if(p>.01f)c.shadow({x,y-10*join,w,h+10*join},corner,.40f*p);
        c.notch(body,corner,top,0,1);
        // No edge across the drop while the two are still one.
        const float whole=side.w>0&&apart.value<.9f?motion::unit((apart.value-.75f)/.15f):1;
        if(join<1&&whole>0)c.box(body,corner,white,.14f*(1-join)*whole,1);
        // Under the pointer the resting capsule lights up: it can be pressed.
        if(!open&&hot==0&&p<.2f)c.box({x+3,max(y,2.f)+1,w-6,h-(join?5:2)},corner-1,white,.13f);
        bool active=timer.active();
        Color tone=timer.finished?0x63e2ac:gold;
        float fraction=active?float(timer.left/timer.length):1.f;
        if(!open)buttons.push_back({body,0});
        if(!open&&shown!=SpeedCircle&&circle()&&side.w>0&&apart.value>.5f)buttons.push_back({{side.x-2,side.y-2,side.w+4,side.h+4},Side});
        // To the left of the capsule: somebody listens or watches.
        if((privacy.mic||privacy.camera)&&prefs.on[SeePrivacy]&&fade>0&&room>=84&&room/2-w/2>=34){
            float d=barFlat()?26:h,cx=x-7-d/2,cy=barFlat()?15:y+h/2;Color tint=privacy.camera?0x3ddc6b:0xff9f0a;
            c.dot(cx,cy,d/2,0,fade);c.dot(cx,cy,d/2-.5f,tint,.55f*fade,1);
            c.sym(privacy.camera?0xe714:0xe720,{cx-d/2,cy-d/2,d,d},12,tint,fade);
        }
        if(fade>0){
            bool banner=!notice.empty()&&!timer.finished&&w>=154;
            float cy=y+h*.5f;
            float center=x+17;
            if(nowPlaying()&&!banner){
                artwork(c,{x+5,cy-9,18,18},4);
                float space=w-70,first=min(titleW,space);
                if(w>=112)c.text(song.title,{x+31,cy-11,first,22},12,white,550,0,fade);
                if(space-first>34)c.text(L"–  "+song.artist,{x+37+first,cy-11,artistW?space-first-6:0,22},12,0xb4b3bb,450,0,fade);
                meter(c,x+w-30,cy,musicTone(0xff91ab));
            }else{
            if(banner)c.sym(symbol,{x+9,cy-10,22,20},14,tint,fade);
            else if(active&&fade>.65f&&!timer.finished)ring(c,center,cy,6.1f,fraction,2,tone);
            else if(!active&&!lap.active()&&moving)c.sym(0xe896,{x+6,cy-10,22,20},13,0x7ad1ff,fade);
            else if(!active&&lap.active())c.sym(0xe916,{x+6,cy-10,22,20},14,mint,fade);
            else c.sym(timer.finished?0xe73e:0xe916,{x+6,cy-10,22,20},14,tone,fade);
            wstring label=banner?notice:timer.finished?ru(L"Время вышло"):active?timer.text():
                lap.active()?lapText(false):moving?amount(transfer.size):ru(L"Таймер");
            c.text(label,{x+27,cy-11,w-36,22},12,white,600,1,fade);
            bool still=active?timer.paused:lap.active()&&!lap.on;
            if(still&&!banner&&w>100)c.sym(0xe769,{x+w-23,cy-10,18,20},10,active?tone:mint,fade);
            else if(!others.empty()&&!banner&&w>100)c.text(L"+"+to_wstring(others.size()),{x+w-27,cy-10,22,20},10.5f,tone,650,1,fade);
            }
        }
        if(p<.42f)return;
        float a=motion::smooth((p-.42f)/.54f);
        // Use the same transformation for drawing and hit testing.
        float full=player?dashW:timerW;
        float s=min(w/full,h/tall);
        float ox=(width-full*s)*.5f,oy=y+(h-tall*s)*.5f;
        Transform tr(c,at(ox,oy,s));
        auto zone=[&](Box b,int id){
            if(open&&p>.86f)buttons.push_back({{ox+b.x*s,oy+b.y*s,b.w*s,b.h*s},id});
        };
        auto pill=[&](Box b,int id,const wchar_t* value,Color tone){
            zone(b,id);
            c.box(b,b.h/2,tone,(hot==id?.29f:.15f)*a);
            c.text(value,b,14,tone,600,1,a);
        };
        if(player){
            dashboard(c,a,zone,[&](float x,int id,wchar_t glyph,bool enabled){
                Box b{x-27,101,54,38};
                if(enabled)zone(b,id);
                if(hot==id&&enabled)c.box(b,18,white,.14f);
                c.sym(glyph,b,id==202?25:20,white,a*(enabled?1.f:.31f));
            });
            return;
        }
        auto round=[&](float x,int id,wchar_t glyph,bool on=false){
            zone({x,19,38,38},id);c.dot(x+19,38,16,on?gold:white,(hot==id?.24f:on?.28f:.105f)*a);
            c.sym(glyph,{x,19,38,38},15,on?gold:white,a);
        };
        if(laps){
            c.glow(53,49,48,48,mint,.12f*a);c.dot(54,53,27,mint,.15f*a);c.sym(0xe916,{29,28,50,50},24,mint,a);
            c.text(lapText(true),{99,15,170,49},lap.ms(clock)>=3600000?27:33,white,600,0,a);
            c.text(ru(L"Секундомер"),{101,58,225,23},13,0xbdbdc6,450,0,a);
            round(266,Laps,0xe823);round(310,ShowDash,0xe72b);
            pill({20,96,188,40},LapToggle,lap.on?ru(L"Стоп"):lap.active()?ru(L"Продолжить"):ru(L"Начать"),mint);
            pill({216,96,132,40},LapReset,ru(L"Сбросить"),0xff827b);
            return;
        }
        const bool choosing=!active||timer.finished||adding;
        c.glow(53,49,48,48,tone,.12f*a);
        if(active&&!timer.finished)ring(c,54,53,26,fraction,4,tone);
        else c.dot(54,53,27,tone,.15f*a);
        c.sym(timer.finished?0xe73e:0xe916,{29,28,50,50},24,tone,a);
        c.text(!active?ru(L"Таймер"):timer.finished?ru(L"Время вышло"):timer.text(),{99,15,choosing?198.f:122.f,49},
               timer.finished?24:active?35:27,white,600,0,a);
        if(active&&!timer.finished&&!adding&&!others.empty()){
            // A click shows the next one.
            wstring rest=ru(L"Ещё ");for(auto& o:others)rest+=(&o==&others[0]?L"":L",  ")+o.text();
            zone({97,58,200,24},Turn);c.text(rest,{101,58,225,23},13,hot==Turn?white:gold,600,0,a);
        }else c.text(adding?ru(L"Ещё один таймер: на сколько?"):!active?ru(L"Выберите длительность"):timer.finished?ru(L"Отсчёт завершён"):
               timer.paused?ru(L"На паузе"):ru(L"До конца таймера"),{101,58,225,23},13,0xbdbdc6,450,0,a);
        if(active&&!timer.finished&&int(others.size())+1<mostTimers)round(222,More,adding?0xe711:0xe710,adding);
        if(!timer.finished)round(266,Laps,0xe916);
        round(310,ShowDash,0xe72b);
        if(choosing){
            const int minutes[]={1,5,15,25};
            const wchar_t* labels[]={ru(L"1 мин"),ru(L"5 мин"),ru(L"15 мин"),ru(L"25 мин")};
            for(int j=0;j<4;j++)pill({20.f+84*j,96,76,40},minutes[j],labels[j],gold);
        }else{
            pill({20,96,132,40},100,timer.paused?ru(L"Продолжить"):ru(L"Пауза"),gold);
            pill({160,96,84,40},1,ru(L"+1 мин"),white);
            pill({252,96,96,40},101,ru(L"Сбросить"),0xff827b);
        }
    }
};
static Capsule capsule;
