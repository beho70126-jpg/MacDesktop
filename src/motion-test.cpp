// Deterministic replay. This program never starts the desktop overlay or reads the user's profile.
#include "common.h"
#include "canvas.h"
#include "desktop.h"
#include "workspace.h"
#include "quick.h"
#include "capsule.h"
#include "sound.h"
#include "notes-view.h"
#include "effects.h"
#include <cassert>
#include <io.h>
#include <fcntl.h>
using namespace motion;

static void verify(){
    Tween a;
    a.play(100,0,1,300,50);
    assert(a.value(133)==0&&a.value(450)==1&&abs(a.value(300)-.5f)<.001f);
    float halfway=a.value(290);
    a.aim(290,0,260);
    assert(abs(a.value(290)-halfway)<.0001f&&a.value(600)==0);
    for(int rate:{60,120,240}){
        Spring spring;
        for(int i=0;i<rate/10;i++)spring.step(1,1.f/rate,32,18);
        assert(spring.value>.9f&&spring.value<1.04f);
        for(int i=0;i<rate;i++)spring.step(0,1.f/rate);
        assert(spring.value==0);
        for(int side=0;side<3;side++){
            prefs.side=side;
            layout.fit(1920,1080,1080,1);
            layout.enter(1);layout.jump(6,1);
            layout.hover=6;layout.focus=6;
            float peak=0;
            for(int frame=0;frame<=rate;frame++){
                layout.advance(1+1000.*frame/rate);
                peak=max(peak,layout.bump);
                assert(layout.zoom[6]>=0&&layout.zoom[6]<=1.0451f);
            }
            assert(peak>.58f&&layout.bump==0&&layout.bounce<0);
            assert(layout.zoom[6]>layout.zoom[5]&&layout.zoom[5]>layout.zoom[4]);
            layout.hover=-1;
            for(int frame=0;frame<=rate;frame++)layout.advance(1001+1000.*frame/rate);
            assert(!layout.advance(2020)&&layout.zoom[6]==0);
        }
    }
    options.launch=options.dock=false;layout.reset();layout.enter(10);layout.jump(1,10);
    assert(layout.bounce==-1&&!layout.advance(20));
    options={};prefs={};
}
static void over(Canvas& c,Canvas& fg,int x,int y,float opacity=1){
    if(opacity<=0)return;
    BLENDFUNCTION b{AC_SRC_OVER,0,BYTE(unit(opacity)*255),AC_SRC_ALPHA};
    if(!AlphaBlend(c.dc,x,y,fg.width,fg.height,fg.dc,0,0,fg.width,fg.height,b))abort();
}
struct Key {int frame;float x,y;};
static Point cursor(int n){
    const Key keys[]={{0,946,701},{33,946,701},{61,1313,1034},{80,1210,1034},
        {145,219,1033},{150,219,1033},{184,530,359},{204,530,359},
        {227,530,533},{245,530,533},{284,1372,203},{297,1372,203},
        {337,1609,1035},{346,1609,1035},{391,1467,203},{406,1467,203},
        {450,1110,640},{495,1110,640},{516,1570,1079},{545,1570,1030},{600,650,1027},
        {645,1324,23},{654,1324,23},{682,1445,86},{699,1445,86},
        {731,990,116},{762,990,116},{790,960,23},{806,960,23},{840,960,23},
        {870,1076,116},{888,1076,116},{911,1105,260},{919,1105,260},
        {959,252,360},{974,252,360},{1025,960,24},{1035,960,24},
        {1076,880,122},{1110,880,122},{1142,1096,260},{1154,1096,260},
        {1186,1247,23},{1198,1247,23},{1232,1216,85},{1262,1338,85},
        {1310,958,1032},{1325,958,1032},{1366,882,610},{1440,882,610}};
    for(int j=1;j<int(size(keys));j++){
        auto p=keys[j-1],q=keys[j];
        if(n<=q.frame){
            float t=smooth(float(n-p.frame)/(q.frame-p.frame));
            return {mix(p.x,q.x,t),mix(p.y,q.y,t)};
        }
    }
    return {650,1027};
}
static void demo(){
    _setmode(_fileno(stdout),_O_BINARY);
    today={2026,12,0,27,17,20,0,0};
    defaultOrder();prefs.autoHide=true;prefs.dark=true;prefs.accent=1;activeName=L"Рабочий стол";
    layout.fit(1920,1080,1080,1);
    Canvas bg(1920,1080),frame(1920,1080),bar(1920,46),dock(layout.w,layout.h),pointer(36,44);
    bg.begin();bg.photo({0,0,1920,1080},3);bg.end();
    pointer.begin();
    initializer_list<Point> shape={{4,4},{4,33},{11,26},{17,39},{23,36},{17,23},{28,23},{4,4}};
    pointer.poly(shape,0x16151b);pointer.poly(shape,white,1,1.9);pointer.end();
    unique_ptr<Canvas> widgets[3];
    for(int j=0;j<3;j++){
        widgets[j]=make_unique<Canvas>(j==2?402:204,204);
        auto& image=*widgets[j];image.begin();
        {Transform tr(image,at(12,12));widget(image,j);}
        image.end();
    }
    unique_ptr<Canvas> work;
    Canvas title(1060,32);
    Fold fold;Slide change;
    layout.enter(0);
    Tween reveal;reveal.play(0,0,1,280);
    auto drawBar=[&]{bar.begin();topBar(bar,1920);bar.end();};
    drawBar();
    Canvas capsuleFrame(Capsule::width,Capsule::height),controls(392,484),newArt(402,204);
    prefs.art=2;newArt.begin();{Transform tr(newArt,at(12,12));widget(newArt,2);}newArt.end();
    quick.level=.58f;controls.begin();quick.draw(controls,0);controls.end();
    capsule.measure(1920);capsule.snap();
    Canvas musicVolume(352,94),notebook(1160,714);
    notebook.begin();notes::example(notebook,false);notebook.end();
    for(int n=0;n<1440;n++){
        double t=n*1000./60;
        Point pointerAt=cursor(n);
        if(n==444)reveal.play(t,1,0,245);
        if(n==515)reveal.play(t,0,1,280);
        float f=reveal.value(t);
        float travel=1-f;
        int dockY=layout.y+round(layout.h*.69f*travel);
        layout.hover=layout.hit(pointerAt.x-layout.x,pointerAt.y-dockY);
        layout.focus=layout.pointer(layout.hover,pointerAt.x-layout.x);
        layout.pressed=(n>=145&&n<150)?Apps:(n>=341&&n<346)?Settings:-1;
        if(n==150||n==346)layout.jump(n==150?Apps:Settings,t);
        if(n==1325){layout.jump(Notes,t);activeName=L"Заметки";running[Notes]=true;drawBar();}
        if(n==150||n==204||n==245){
            if(work){
                change.start(work,1);change.progress.play(t,0,1,235);
            }
            work=make_unique<Canvas>(1060,640);
            spaceUI.switchTo(n==150?Library:n==204?Appearance:Animation);
            if(n==150)spaceUI.tiles.play(t,0,1,380);
            title.begin();title.box({0,0,1060,32},0,0x212125);
            title.text(n==150?L"Приложения — MacDesktop":L"MacDesktop — Настройки",{16,0,570,32},13,white);
            title.sym(0xe921,{922,0,46,32},10,white);title.sym(0xe922,{968,0,46,32},10,white);
            title.sym(0xe8bb,{1014,0,46,32},11,white);title.end();
            running[Apps]=n==150;running[Settings]=n!=150;
        }
        if(n==150||n==297||n==346||n==406){
            activeName=n==150||n==346?L"MacDesktop":L"Рабочий стол";drawBar();
        }
        if(n==406)running[Settings]=false;
        layout.advance(t);
        dock.begin();layout.draw(dock,t);dock.end();
        BitBlt(frame.dc,0,0,1920,1080,bg.dc,0,0,SRCCOPY);
        over(frame,bar,0,round(-46*(1-smooth(t/335))),smooth(t/335));
        for(int j=0;j<3;j++){
            float p=unit((t-45-60*j)/390);
            over(frame,*widgets[j],6+(j==1?198:0)-round(8*(1-smooth(p))),
                53+(j==2?198:0)+round(34*(1-smooth(p))),smooth(p));
        }
        if(n>=974)over(frame,newArt,6,251,smooth((n-974)/22.2f));
        if(n>=654&&n<710){
            float f=n<699?smooth((n-654)/12.9f):1-smooth((n-699)/8.1f);
            over(frame,controls,1150,43-round(14*(1-f)),f);
        }
        if(n==699||n==840)capsule.unfold(true);
        if(n==762)capsule.action(15,t);
        if(n==888)capsule.action(101,t);
        if(n==919)capsule.action(0,t);
        capsule.over=n>=802&&n<840;
        if(n==986){
            auto& track=capsule.song;track.playing=track.previous=track.toggle=track.next=true;
            track.title=L"После заката";track.artist=L"Северная студия";track.duration=240;
            capsule.demoArt=true;
        }
        if(n==1035){capsule.player=true;capsule.unfold(true);}
        if(n==1110)capsule.song.playing=false;
        if(n==1154)capsule.unfold(false);
        if(n>=986){
            capsule.beat=t;capsule.song.sampled=GetTickCount64();
            capsule.song.position=115+(min(n,1110)-986)/60.;
        }
        capsule.poll(t);capsule.advance(t);
        capsuleFrame.begin();capsule.draw(capsuleFrame);capsuleFrame.end();
        over(frame,capsuleFrame,610,round(-46*(1-smooth(t/335))),smooth(t/335));
        if(n>=1198&&n<1310){
            float alpha=n<1298?smooth((n-1198)/11.7f):1-smooth((n-1298)/11.f);
            float level=n<1232?.285f:clamp((pointerAt.x-1147)/239.f,.285f,.8f);
            volume.set(level,false,t,false);
            musicVolume.begin();volume.draw(musicVolume,t);musicVolume.end();
            over(frame,musicVolume,1071,40-round(16*(1-alpha)),alpha);
        }
        if(n>=1325){
            float a=smooth((n-1325)/16.f);
            over(frame,notebook,380,182+round(8*(1-a)),a);
        }
        if(work&&n<435){
            if(n<297){
                work->begin();spaceUI.paint(*work,1060,640,t);work->end();
            }
            if(n==297||n==346||n==406){
                fold.clear();
                Box target=layout.hits[Settings];
                target.x+=layout.x+(target.w-56)/2;target.y+=layout.y+(target.h-56)/2;
                target.w=target.h=56;
                if(!fold.prepare(*work,{430,219,1060,640},target,0))abort();
            }
            float alpha=ease((t-2500)/265);
            if(n>=297)alpha=n>=346&&n<406?smooth(((n-346)/25.5f-.78f)/.14f):0;
            if(alpha>0){
                over(frame,title,430,187,alpha);over(frame,change.compose(*work,t),430,219,alpha);
            }
            if(n>=297){
                float p=n<346?unit((n-297)/28.5f):n<406?1-unit((n-346)/25.5f):unit((n-406)/28.5f);
                if(p>0&&p<1){
                    fold.draw(p);
                    over(frame,*fold.surface,fold.x,fold.y,(1-smooth((p-.71f)/.29f))*(n>=346&&n<406?smooth(p/.14f):1));
                }
            }
        }
        over(frame,dock,layout.x,dockY,f);
        over(frame,pointer,lround(pointerAt.x)-4,lround(pointerAt.y)-4);
        GdiFlush();
        if(fwrite(frame.pixels,4,1920*1080,stdout)!=1920*1080)abort();
    }
    fold.clear();
}
int main(int argc,char** argv){
    verify();
    if(argc==2&&string(argv[1])=="--video"){
        CoInitialize(nullptr);startGraphics();demo();stopGraphics();CoUninitialize();
    }else puts("PASS elapsed time, reversal, launch, hover, settling and disabled motion at 60/120/240");
}
