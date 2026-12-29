#pragma once
#include "desktop.h"
#include "motion.h"
// The greeting: a word written by hand over the blurred wallpaper, in every language of the program by turns.
struct Greeting {
    static constexpr float width=760,height=440,letters=2300,turn=3500,ready=letters+600; // units, milliseconds
    static constexpr int words=6;
    static constexpr float all=turn*words;
    using Curve=array<float,6>; // two control points and the end. The letters stand on y=0, x begins where the last one ended
    struct Letter {vector<Curve> curves;float dotX=0,dotY=0;};
    struct Stroke {vector<Point> at;vector<float> way;}; // the points and how long the word is up to each
    struct Word {vector<Stroke> strokes;float left=0,right=0,length=0;};
    static const Letter& letter(wchar_t ch){
        static const map<wchar_t,Letter> table={
            {L'h',{{{26,-16,66,-72,66,-116},{66,-146,40,-146,37,-108},{34,-68,30,-32,27,0},{32,-38,48,-64,65,-64},{84,-64,79,-38,75,-20},{71,-2,80,2,92,-3}}}},
            {L'e',{{{20,-11,44,-26,44,-46},{44,-68,14,-70,10,-36},{7,-10,22,2,40,-1}}}},
            {L'l',{{{28,-6,60,-66,60,-116},{60,-146,35,-146,31,-108},{26,-60,20,0,50,-1}}}},
            {L'o',{{{16,-2,22,-16,26,-30},{32,-52,48,-64,64,-64},{86,-64,94,-46,89,-28},{84,-8,68,1,53,0},{32,-1,24,-20,32,-40},{40,-60,64,-66,80,-56},{94,-47,112,-49,128,-62}}}},
            {L'a',{{{14,-4,18,-24,26,-40},{34,-58,54,-70,74,-58},{54,-70,34,-58,26,-40},{16,-18,22,1,42,0},{60,-1,70,-30,74,-58},{70,-36,68,-18,70,-10},{73,3,86,0,98,-4}}}},
            {L'j',{{{-3,-30,-8,4,-14,28},{-20,52,-46,54,-48,38},{-50,20,-10,10,22,-14}},4,-94}},
            {L'п',{{{12,-6,22,-40,30,-62},{26,-40,22,-20,20,0},{26,-36,42,-64,58,-64},{76,-64,72,-38,68,-20},{64,-2,74,2,86,-3}}}},
            {L'р',{{{12,-6,22,-40,30,-62},{24,-24,16,18,9,52},{18,8,30,-64,58,-64},{76,-64,72,-38,68,-20},{64,-2,74,2,86,-3}}}},
            {L'и',{{{12,-6,20,-40,28,-62},{24,-42,14,0,36,0},{54,0,64,-34,70,-62},{66,-40,60,-2,76,0},{84,1,90,-2,96,-5}}}},
            {L'і',{{{12,-6,20,-40,28,-62},{24,-40,16,0,34,0},{42,0,48,-2,54,-5}},33,-94}},
            {L'в',{{{24,-8,52,-70,52,-112},{52,-142,28,-142,25,-106},{22,-60,14,0,40,0},{66,0,74,-32,62,-47},{54,-58,36,-54,42,-40},{46,-27,66,-29,84,-34}}}},
            {L'т',{{{12,-6,22,-40,30,-62},{26,-40,22,-20,20,0},{24,-36,38,-64,52,-64},{68,-64,62,-30,58,0},{62,-36,76,-64,90,-64},{108,-64,104,-38,100,-20},{96,-2,106,2,118,-3}}}}};
        return table.at(ch==L'е'?L'e':ch); // the Cyrillic one looks the same
    }
    static void add(Word& w,Point from,const vector<Curve>& curves,float x){
        Stroke s;Point p=from;s.at={p};s.way={w.length};
        extend(w,s,curves,x);w.strokes.push_back(move(s));
    }
    static void extend(Word& w,Stroke& s,const vector<Curve>& curves,float x){
        for(auto& c:curves){
            const Point p=s.at.back();
            for(int i=1;i<=24;i++){
                const float t=i/24.f,u=1-t,k0=u*u*u,k1=3*u*u*t,k2=3*u*t*t,k3=t*t*t;
                const Point q{k0*p.x+k1*(x+c[0])+k2*(x+c[2])+k3*(x+c[4]),k0*p.y+k1*c[1]+k2*c[3]+k3*c[5]};
                w.length+=hypotf(q.x-s.at.back().x,q.y-s.at.back().y);
                s.at.push_back(q);s.way.push_back(w.length);
            }
        }
    }
    static Word joined(const wchar_t* text){
        Word w;Stroke s;s.at={{0,0}};s.way={0};vector<Point> dots;float x=0;
        for(auto p=text;*p;p++){
            auto l=letter(*p);const float y=s.at.back().y;
            if(y<-20)l.curves[0][1]=y-.3f*l.curves[0][0]; // the letter before ended high: go on from there
            if(l.dotY)dots.push_back({x+l.dotX,l.dotY});
            extend(w,s,l.curves,x);x=s.at.back().x;
        }
        w.strokes={move(s)};
        for(auto d:dots)add(w,d,{{0,d.y+1,0,d.y+2,0,d.y+3}},d.x);
        return w;
    }
    static const Word& word(int lang){
        static const array<Word,words> out=[]{
            array<Word,words> a{joined(L"привет"),joined(L"привіт"),joined(L"hallo"),joined(L"hello"),joined(L"ahoj"),Word{}};
            static const pair<Point,vector<Curve>> signs[]={
                {{38,-130},{{34,-112,22,-92,8,-76}}},{{26,-96},{{26,-64,26,-32,26,0}}},
                {{64,-130},{{60,-114,54,-100,44,-86}}},{{54,-106},{{72,-106,90,-106,108,-107},{106,-98,102,-92,96,-84}}},
                {{77,-104},{{77,-70,78,-34,77,-8},{76,4,68,-2,60,-10}}},{{58,-68},{{54,-54,48,-42,40,-30}}},{{94,-68},{{100,-56,106,-44,112,-32}}},
                {{170,-128},{{164,-100,156,-74,146,-50},{162,-38,178,-20,188,-4}}},{{188,-88},{{184,-52,168,-20,138,-2}}},{{134,-84},{{154,-86,176,-88,196,-91}}},
                {{208,-120},{{222,-120,236,-121,250,-122},{244,-110,236,-98,226,-88}}},{{226,-88},{{236,-60,234,-22,229,-4},{224,4,216,-4,209,-11}}},{{200,-60},{{220,-61,242,-62,262,-63}}}};
            for(auto& [from,curves]:signs)add(a[Zh],from,curves,0);
            for(auto& w:a){
                w.left=1e9f;w.right=-1e9f;
                for(auto& s:w.strokes)for(auto p:s.at){w.left=min(w.left,p.x);w.right=max(w.right,p.x);}
            }
            return a;
        }();
        return out[lang];
    }
    // The strokes up to this part of the word, moved into the middle of the picture.
    static vector<vector<Point>> written(int lang,float part){
        const auto& w=word(lang);const float end=w.length*clamp(part,0.f,1.f),k=min(1.35f,690/(w.right-w.left)),x=width/2-(w.left+w.right)/2*k,y=228;
        vector<vector<Point>> out;
        for(auto& s:w.strokes){
            if(s.way[0]>end)break;
            vector<Point> line;size_t i=0;
            for(;i<s.at.size()&&s.way[i]<=end;i++)line.push_back({x+s.at[i].x*k,y+s.at[i].y*k});
            if(i<s.at.size()){const float f=(end-s.way[i-1])/max(.001f,s.way[i]-s.way[i-1]);
                line.push_back({x+motion::mix(s.at[i-1].x,s.at[i].x,f)*k,y+motion::mix(s.at[i-1].y,s.at[i].y,f)*k});}
            out.push_back(move(line));
        }
        return out;
    }
    static Box button(){return {width/2-84,378,168,42};}
    // The language of the user comes first, the others follow.
    static int spoken(float time){return (language()+int(max(0.f,time)/turn))%words;}
    // time: milliseconds since the first letter.
    static void draw(Canvas& c,float time){
        const float now=fmodf(max(0.f,time),turn),t=clamp(now/letters,0.f,1.f),late=clamp((time-letters)/(ready-letters),0.f,1.f);
        const float seen=clamp((turn-now)/350,0.f,1.f);
        if(t>0){
            const auto p=written(spoken(time),t*.55f+motion::smooth(t)*.45f);
            auto pen=[&](float wide,float down,Color tone,float a){
                c.path({p[0][0].x,p[0][0].y+down},[&](auto s){
                    for(size_t n=0;n<p.size();n++){
                        if(n){s->EndFigure(D2D1_FIGURE_END_OPEN);s->BeginFigure({p[n][0].x,p[n][0].y+down},D2D1_FIGURE_BEGIN_HOLLOW);}
                        for(size_t i=1;i<p[n].size();i++)s->AddLine({p[n][i].x,p[n][i].y+down});
                    }
                },tone,a*seen,wide);
            };
            pen(23,3,0x05060c,.05f);pen(17,2,0x05060c,.08f);pen(12,0,white,1);
        }
        if(late>0){
            c.text(ru(L"Добро пожаловать в MacDesktop"),{0,322+10*(1-late),width,34},21,white,500,1,late*.92f);
            const Box b=button();c.box(b,21,white,.20f*late);c.box({b.x+.5f,b.y+.5f,b.w-1,b.h-1},20.5f,white,.42f*late,1);
            c.text(ru(L"Начать"),b,15,white,600,1,late);
        }
    }
    // The wallpaper of the desktop, out of focus: when the greeting goes away, the picture becomes sharp.
    static void behind(Canvas& c){
        c.begin();c.photo({0,0,float(c.width),float(c.height)},landscapes[wallNow()],dayMinute());c.end();GdiFlush();
        const int w=c.width,h=c.height;const float k=max(.5f,h/1080.f);
        auto shot=Shot::from(c.pixels,w,h,{0,0,w,h});vector<uint32_t> out;if(!shot)return;
        GlassMath::plate(out,shot.get(),-4,-4,w+8,h+8,0,{46,1,0,2,0x080a14,.30f,0,0},k);
        for(int j=0;j<h;j++)memcpy(static_cast<uint32_t*>(c.pixels)+size_t(j)*w,&out[size_t(j+4)*(w+8)+4],size_t(w)*4);
    }
};
