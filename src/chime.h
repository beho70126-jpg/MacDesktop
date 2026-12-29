#pragma once
#include <mmsystem.h>
// Short sounds of our own, worked out when first needed. A file with the same name in the folder "sounds" replaces one.
namespace chime {
enum Kind {Open,Close,Tap,Notice,Shutter,Trash,Kinds};
constexpr const wchar_t* names[Kinds]={L"open",L"close",L"tap",L"notice",L"shutter",L"trash"};
inline bool ringing=false; // the alarm must not be cut off
static wstring folder(){return root+L"\\sounds";}
static vector<BYTE> make(Kind kind){
    constexpr int rate=44100;struct Note {double at,from,to,length,loud;};
    vector<Note> notes;double hiss=0,length=.2;
    switch(kind){
    case Open:notes={{0,520,780,.09,.30},{.05,780,1040,.10,.22}};break;
    case Close:notes={{0,760,480,.10,.28}};length=.15;break;
    case Tap:notes={{0,1400,900,.022,.30}};length=.05;break;
    case Notice:notes={{0,880,880,.34,.26},{.11,1318.5,1318.5,.42,.24}};length=.6;break;
    case Shutter:hiss=.32;length=.13;break;
    case Trash:hiss=.24;notes={{0,240,120,.12,.24}};length=.26;break;
    default:;
    }
    int n=int(rate*length);vector<short> wave(n);unsigned seed=71;double soft=0;
    for(int i=0;i<n;i++){
        double t=double(i)/rate,v=0;
        for(auto& p:notes)if(double q=t-p.at;q>=0&&q<p.length*3){
            double turn=6.283185307*(p.from*q+(p.to-p.from)*min(q,p.length)*min(q,p.length)/(2*p.length)+(q>p.length?(p.to-p.from)*(q-p.length):0));
            v+=p.loud*(sin(turn)+.22*sin(2*turn))*exp(-q/p.length*2.2)*min(1.,q*700);
        }
        if(hiss){
            seed=seed*1664525+1013904223;double noise=int(seed>>16&0xffff)/32768.-1;soft+=(noise-soft)*(kind==Trash?.25:.6);
            double shape=kind==Shutter?exp(-t*70)+(t>.055?.8*exp(-(t-.055)*80):0):sin(min(1.,t/.24)*3.14159)*(.6+.4*sin(t*160));
            v+=hiss*soft*shape;
        }
        wave[i]=short(clamp(v*min(1.,(length-t)*200),-1.,1.)*21000);
    }
    vector<BYTE> out;auto word=[&](DWORD x,int k){for(int i=0;i<k;i++)out.push_back(BYTE(x>>(8*i)));};auto tag=[&](const char* s){out.insert(out.end(),s,s+4);};
    tag("RIFF");word(36+n*2,4);tag("WAVE");tag("fmt ");word(16,4);word(1,2);word(1,2);word(rate,4);word(rate*2,4);word(2,2);word(16,2);tag("data");word(n*2,4);
    auto p=reinterpret_cast<BYTE*>(wave.data());out.insert(out.end(),p,p+n*2);return out;
}
static void play(Kind kind){
#ifndef LOCAL_TEST
    static vector<BYTE> ready[Kinds];if(ringing)return;
    wstring own=folder()+L"\\"+names[kind]+L".wav";
    if(exists(own)&&PlaySoundW(own.c_str(),nullptr,SND_FILENAME|SND_ASYNC|SND_NODEFAULT))return;
    if(ready[kind].empty())ready[kind]=make(kind);
    PlaySoundW(LPCWSTR(ready[kind].data()),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
#else
    (void)kind;
#endif
}
}