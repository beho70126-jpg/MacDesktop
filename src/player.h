#pragma once
#include "capsule.h"
// The music on the whole screen: the cover, its colours behind it, the position and the volume.
// The program that plays the music stays where it is, this is only its face.
struct FullPlayer {
    enum {Close=1,Line=2,Loud=3,Mute=4}; // the buttons of the music have the numbers of transport::Command
    int hot=-1,pressed=-1;
    double wanted=-1;            // the place of the song under the dragged knob, in seconds
    vector<pair<Box,int>> areas; // in pixels of the window
    shared_ptr<vector<BYTE>> seen;
    vector<uint32_t> mist;       // the blurred cover, 32 by 32
    void forget(){seen.reset();mist={};areas.clear();hot=pressed=-1;wanted=-1;}
    int hit(float x,float y)const{
        for(auto it=areas.rbegin();it!=areas.rend();++it)if(it->first.has(x,y))return it->second;
        return -1;
    }
    // How far along a slider the pointer is, or -1.
    float along(int id,float x)const{
        for(auto& [b,n]:areas)if(n==id)return clamp((x-b.x)/b.w,0.f,1.f);
        return -1;
    }
    void behind(Canvas& c,const Track& song){
        const float w=c.width,h=c.height;
        if(song.art!=seen){
            seen=song.art;mist.clear();
            if(seen&&seen->size()==128*128*4){
                Shot s;s.w=s.h=128;s.px.resize(128*128);memcpy(s.px.data(),seen->data(),seen->size());
                mist=s.blurred(44).px;for(auto& p:mist)p|=0xff000000;
            }
        }
        ID2D1Bitmap* image=nullptr;const UINT n=lround(sqrt(double(mist.size())));
        auto format=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        if(n&&SUCCEEDED(c.rt->CreateBitmap({n,n},mist.data(),n*4,format,&image))){
            c.rt->DrawBitmap(image,D2D1::RectF(0,0,w,h),1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);drop(image);
        }else c.grad({0,0,w,h},0,0x8e3a52,0x2b1830,1,1,true);
        c.grad({0,0,w,h},0,0x0a0a10,0x0a0a10,.30f,.62f);
    }
    void draw(Canvas& c,Capsule& cap){
        const Track& song=cap.song;const bool music=song.active();const Color soft=0xd4d3da;
        areas.clear();behind(c,song);
        const float k=min(c.width/1200.f,c.height/800.f),ox=(c.width-1200*k)/2,oy=(c.height-800*k)/2;
        auto zone=[&](Box b,int id){areas.push_back({{ox+b.x*k,oy+b.y*k,b.w*k,b.h*k},id});};
        {
            Transform corner(c,at(c.width-66*k,22*k,k));
            areas.push_back({{c.width-66*k,22*k,44*k,44*k},Close});
            c.dot(22,22,19,white,hot==Close?.26f:.13f);c.sym(0xe711,{0,0,44,44},14,white);
        }
        Transform tr(c,at(ox,oy,k));
        // The cover steps back a little while the music stands still.
        const float side=song.playing?392:344;const Box cover{600-side/2,266-side/2,side,side};
        c.shadow(cover,26,.45f,1.6f);
        if(music)cap.artwork(c,cover,24);
        else{c.box(cover,24,white,.10f);c.sym(0xe8d6,cover,96,white,.5f);}
        c.text(music?song.title:ru(L"Ничего не играет"),{150,484,900,46},33,white,700,1);
        c.text(!music?ru(L"Включите музыку или видео"):song.artist.empty()?ru(L"Медиаплеер"):song.artist,{150,528,900,30},19,soft,500,1);
        if(music&&song.duration>0){
            const double now=wanted>=0?wanted:song.elapsed(GetTickCount64());const float part=clamp(now/song.duration,0.,1.);
            const bool on=song.seek&&(hot==Line||pressed==Line);
            c.box({360,582,480,5},2.5f,white,.24f);if(part>0)c.box({360,582,max(5.f,480*part),5},2.5f,white,.92f);
            if(on)c.dot(360+480*part,584.5f,8,white);
            c.text(durationLabel(now),{360,592,90,22},13,soft,550);
            c.text(L"−"+durationLabel(max(0.,song.duration-now)),{750,592,90,22},13,soft,550,2);
            if(song.seek)zone({360,572,480,25},Line);
        }
        auto button=[&](float x,float r,int id,wchar_t glyph,float size,bool enabled){
            const Box b{x-r,650-r,2*r,2*r};if(enabled)zone(b,id);
            if(enabled&&hot==id)c.dot(x,650,r,white,.16f);
            c.sym(glyph,b,size,white,enabled?1.f:.3f);
        };
        button(500,31,transport::Previous,0xe892,29,music&&song.previous);
        button(600,38,transport::Toggle,music&&song.playing?0xe769:0xe768,41,music&&song.toggle);
        button(700,31,transport::Next,0xe893,29,music&&song.next);
        if(cap.loud>=0){
            const float v=cap.mute?0:cap.loud;
            zone({392,707,34,34},Mute);zone({436,712,328,24},Loud);
            c.sym(v<=0?0xe74f:v<.33f?0xe993:v<.67f?0xe994:0xe995,{392,707,34,34},19,white,hot==Mute?1:.8f);
            c.box({436,722,328,4},2,white,.24f);if(v>0)c.box({436,722,max(4.f,328*v),4},2,white,.88f);
            c.dot(436+328*v,724,hot==Loud||pressed==Loud?9.f:7.f,white);
            c.text(to_wstring(lround(v*100)),{774,713,50,22},13,soft,550);
        }
    }
};
static FullPlayer stage;
