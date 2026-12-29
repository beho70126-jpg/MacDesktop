#pragma once
#include <cstdint>
#include <memory>
struct Track {
    wstring source,title,artist;
    bool playing=false,previous=false,toggle=false,next=false,seek=false;
    double position=0,duration=0;
    ULONGLONG sampled=0;
    shared_ptr<vector<BYTE>> art,large; // squares of pixels; the large one only while the full-screen player is open
    bool active()const{return !title.empty();}
    double elapsed(ULONGLONG t)const{
        return clamp(position+(playing&&t>sampled?(t-sampled)/1000.:0.),0.,duration);
    }
};
namespace transport {
enum Command {Previous=201,Toggle,Next,Seek};
#ifdef LOCAL_TEST
inline void start(HWND){}
inline bool words(const uint32_t*,int,int,wstring&){return false;}
inline void request(int,const Track&,double=0){}
inline void detail(bool){}
inline bool read(Track&){return false;}
inline void stop(){}
inline bool position(double&,double&){return false;}
#else
void start(HWND target);
void request(int cmd,const Track& shown,double at=0); // at: the new position in seconds, for Seek
void detail(bool on); // whether the large cover is wanted
bool read(Track& value);
void stop();
bool position(double& latitude,double& longitude);
// The words on a picture, read by Windows itself. False when it has no language for that.
bool words(const uint32_t* px,int w,int h,wstring& out);
#endif
}
