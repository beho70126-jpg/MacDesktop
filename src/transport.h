#pragma once
#include <cstdint>
#include <memory>
struct Track {
    wstring source,title,artist;
    bool playing=false,previous=false,toggle=false,next=false;
    double position=0,duration=0;
    ULONGLONG sampled=0;
    shared_ptr<vector<BYTE>> art;
    bool active()const{return !title.empty();}
    double elapsed(ULONGLONG t)const{
        return clamp(position+(playing&&t>sampled?(t-sampled)/1000.:0.),0.,duration);
    }
};
namespace transport {
enum Command {Previous=201,Toggle,Next};
#ifdef LOCAL_TEST
inline void start(HWND){}
inline bool words(const uint32_t*,int,int,wstring&){return false;}
inline void request(int,const Track&){}
inline bool read(Track&){return false;}
inline void stop(){}
inline bool position(double&,double&){return false;}
#else
void start(HWND target);
void request(int cmd,const Track& shown);
bool read(Track& value);
void stop();
bool position(double& latitude,double& longitude);
// The words on a picture, read by Windows itself. False when it has no language for that.
bool words(const uint32_t* px,int w,int h,wstring& out);
#endif
}
