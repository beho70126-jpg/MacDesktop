#pragma once
#include <chrono>

// Time is in milliseconds. The same timeline drives the live UI and the demo.
namespace motion {
inline double now(){
    using namespace chrono;
    return duration<double,milli>(steady_clock::now().time_since_epoch()).count();
}
inline float unit(double t){return float(clamp(t,0.,1.));}
inline float smooth(float t){t=unit(t);return t*t*(3-2*t);}
inline float ease(float t){t=unit(t);return 1-(1-t)*(1-t)*(1-t);}
inline float pop(float t){
    t=unit(t)-1;
    return 1+t*t*(2.35f*t+1.35f);
}
inline float mix(float a,float b,float t){return a+(b-a)*t;}

struct Options {
    bool dock=true,desktop=true,panels=true,fold=true,launch=true;
    int speed=1,limit=120;
    float duration(float ms)const{return ms*(speed==0?1.45f:speed==2?.68f:1.f);}
    void load(){
        auto read=[](const wchar_t* name,int def){return int(GetPrivateProfileIntW(L"Motion",name,def,ini.c_str()));};
        dock=read(L"Dock",1)!=0;desktop=read(L"Desktop",1)!=0;
        panels=read(L"Panels",1)!=0;fold=read(L"Fold",1)!=0;launch=read(L"Launch",1)!=0;
        speed=clamp(read(L"Speed",1),0,2);
        limit=read(L"FPS",120);if(limit!=60&&limit!=120&&limit!=240)limit=120;
    }
    bool write(FILE* f)const{
        return fprintf(f,"[Motion]\r\nDock=%d\r\nDesktop=%d\r\nPanels=%d\r\nFold=%d\r\nLaunch=%d\r\nSpeed=%d\r\nFPS=%d\r\n",
                      dock,desktop,panels,fold,launch,speed,limit)>0;
    }
};
inline Options options;

struct Tween {
    double start=0;
    float span=0,from=0,to=0;
    float progress(double time)const{return span>0?unit((time-start)/span):1.f;}
    float value(double time)const{return mix(from,to,smooth(progress(time)));}
    bool active(double time)const{return time<start+span&&from!=to;}
    void snap(float target){from=to=target;start=span=0;}
    void play(double time,float a,float b,float duration,float delay=0){
        start=time+options.duration(delay);span=options.duration(duration);from=a;to=b;
        if(span<=0)snap(b);
    }
    void aim(double time,float target,float ms,float delay=0){
        if(ms<=0){snap(target);return;}
        if(to==target)return;
        float current=value(time);
        play(time,current,target,ms*clamp(abs(target-current),.32f,1.f),delay);
    }
};

// Closed-form spring. Preserve velocity as a pointer reverses direction.
struct Spring {
    float value=0,velocity=0;
    void snap(float x=0){value=x;velocity=0;}
    bool step(float target,float seconds,float decay=28,float frequency=17){
        float d=value-target;
        if(abs(d)<.001f&&abs(velocity)<.025f){snap(target);return false;}
        float k=expf(-decay*seconds),a=cosf(frequency*seconds),b=sinf(frequency*seconds);
        float q=(velocity+decay*d)/frequency;
        value=target+k*(d*a+q*b);
        velocity=k*(velocity*a-(frequency*d+decay*q)*b);
        return true;
    }
};

// One-shot high-resolution waits. With no work scheduled the message loop sleeps.
struct FrameClock {
    HANDLE timer=nullptr;
    bool pending=false,battery=false;
    double previous=0;
    void init(){
        timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
        if(!timer)timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
        power();
    }
    void power(){
        SYSTEM_POWER_STATUS status{};
        battery=GetSystemPowerStatus(&status)&&status.ACLineStatus==0;
    }
    void request(){
        if(pending||!timer)return;
        double delay=previous+1000./(battery?60:options.limit)-now();
        LARGE_INTEGER due{};due.QuadPart=-max(1LL,llround(10000*delay));
        pending=SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)!=0;
    }
    void stop(){
        if(timer)CancelWaitableTimer(timer);
        pending=false;
    }
    ~FrameClock(){if(timer)CloseHandle(timer);}
};
inline FrameClock frames;
}
