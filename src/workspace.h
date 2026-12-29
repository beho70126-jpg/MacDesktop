#pragma once
#include <shlwapi.h>
#include <filesystem>
namespace fs=std::filesystem;

#include "live.h"

static wstring known(REFKNOWNFOLDERID id){
    PWSTR p=nullptr;wstring result;
    if(SUCCEEDED(SHGetKnownFolderPath(id,KF_FLAG_DONT_VERIFY,nullptr,&p))){result=p;CoTaskMemFree(p);}
    return result;
}
static void openPath(const wstring& value){
    if(value.empty()||INT_PTR(ShellExecuteW(nullptr,L"open",value.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
        warn(ru(L"Не удалось открыть. Проверьте, установлено ли приложение для этого действия."));
}
static void openFolder(const wstring& value){
    if(!value.empty())ShellExecuteW(nullptr,L"open",L"explorer.exe",(L"\""+value+L"\"").c_str(),nullptr,SW_SHOW);
}
static wstring leaf(const wstring& path){
    auto pos=path.find_last_of(L"\\/");
    return pos==wstring::npos||pos+1==path.size()?path:path.substr(pos+1);
}
#include "listing.h"
#include "files.h"
#include "albums.h"
struct Tab {
    wstring path;
    vector<wstring> back,next;
    Tab(wstring value):path(value){}
};
enum Page {Library,Appearance,WeatherPage,Protection,Manager,Animation,Gallery,WidgetsPage,IslandPage,DockPage,BarPage,ExtraPage,LookPage,ScreensPage,AlbumsPage};
struct Theme {const wchar_t* name;bool dark,glass;int bar,accent,backdrop;};
static const Theme looks[]={{ru(L"Стекло"),true,true,2,0,0},{ru(L"Светлая"),false,true,3,0,2},{ru(L"Альпы"),true,true,3,1,1},{ru(L"Строгая"),true,false,1,5,0}};
struct Space {
    Page page=Library;
    vector<pair<Box,int>> targets;
    int hot=-1,focus=-1,scroll=0,maxScroll=0,tab=0,chosen=-1;
    bool list=false,failed=false;
    vector<Tab> tabs;
    vector<FileItem> entries;
    Listing listing,above,below;            // below and above: the side columns
    vector<FileItem> aboveItems,belowItems;
    wstring belowPath;
    Albums albums;
    set<int> marked;        // several chosen files
    int tagOnly=-1;         // show only the files with this mark
    enum Tool {NoTool,Room,Twins,Rename};
    int tool=NoTool;        // what lies over the list of files
    wstring toolPath;
    Digger digger;
    Renaming renaming;
    set<int> doomed;        // the copies to be thrown away
    Details details;
    function<void(const wstring&)> unpack; // opens a file that lies inside an archive
    wstring pathOf(int i)const{return joined(tabs[tab].path,entries[i].name);}
    vector<wstring> selection()const{
        vector<wstring> out;
        for(int i:marked)if(i<int(entries.size()))out.push_back(pathOf(i));
        if(out.empty()&&chosen>=0&&chosen<int(entries.size()))out.push_back(pathOf(chosen));
        return out;
    }
    void openTool(int kind,const wstring& path){
        tool=kind;toolPath=path;doomed.clear();resetScroll();chosen=focus=-1;
        if(kind==Rename){digger.stop();focus=25;}
        else digger.start(kind==Twins,path,listing.notify,WM_APP+44);
    }
    void closeTool(){tool=NoTool;digger.stop();renaming={};doomed.clear();resetScroll();focus=-1;}
    vector<int> view;
    wstring lastFilter;
    int columns=1,rows=1,wheelRemainder=0;
    bool revealChosen=false;
    int chosenRow()const{
        auto pos=lower_bound(view.begin(),view.end(),chosen);
        return pos!=view.end()&&*pos==chosen?int(pos-view.begin())/columns:-1;
    }
    bool canOpenChosen()const{
        int row=chosenRow();
        return chosen>=0&&!revealChosen&&row>=scroll&&row<scroll+rows;
    }
    motion::Tween scrollY;
    void resetScroll(){
        scroll=maxScroll=wheelRemainder=0;scrollY.snap(0);revealChosen=false;
    }
    void goToRow(int row){
        scroll=clamp(row,0,maxScroll);
        double now=motion::now();
        if(motion::options.panels&&abs(scroll-scrollY.value(now))<=10)
            scrollY.aim(now,float(scroll),185);
        else scrollY.snap(float(scroll));
    }
    void wheel(int delta){
        wheelRemainder+=delta;
        int steps=wheelRemainder/WHEEL_DELTA;
        wheelRemainder%=WHEEL_DELTA;
        if(steps){
            goToRow(scroll-steps*(list?3:1));
            if(!canOpenChosen())chosen=-1;
        }
    }
    bool selectFile(WPARAM key){
        if(key!=VK_HOME&&key!=VK_END&&key!=VK_LEFT&&key!=VK_RIGHT&&
            key!=VK_UP&&key!=VK_DOWN&&key!=VK_PRIOR&&key!=VK_NEXT)return false;
        index();
        if(view.empty())return true;
        int i=int(lower_bound(view.begin(),view.end(),chosen)-view.begin());
        int last=int(view.size())-1;
        if(key==VK_HOME)i=0;
        else if(key==VK_END)i=last;
        else if(i>last||view[i]!=chosen)i=scroll*columns;
        else if(key==VK_LEFT)--i;
        else if(key==VK_RIGHT)++i;
        else if(key==VK_UP)i-=columns;
        else if(key==VK_DOWN)i+=columns;
        else i+=(key==VK_PRIOR?-1:1)*columns*rows;
        i=clamp(i,0,last);
        chosen=view[i];focus=-1;marked.clear();
        if(i/columns<scroll)goToRow(i/columns);
        else if(i/columns>=scroll+rows)goToRow(i/columns-rows+1);
        return true;
    }
    bool rebuild=true;
    Box desk{};    // the small desktop on the widgets page
    float mapK=1;  // its size against the screen
    void clearEntries(){
        listing.cancel();resetScroll();entries.clear();entries.shrink_to_fit();
        view.clear();view.shrink_to_fit();rebuild=true;chosen=-1;
        marked.clear();aboveItems.clear();belowItems.clear();belowPath.clear();if(tool)closeTool();
    }
    void index(){
        if(!rebuild&&filter==lastFilter)return;
        view.clear();
        for(int i=0;i<int(entries.size());++i)
            if((filter.empty()||StrStrIW(entries[i].name.c_str(),filter.c_str()))&&
               (tagOnly<0||tags.of(pathOf(i))==tagOnly))view.push_back(i);
        lastFilter=filter;rebuild=false;
    }
    wstring filter,location;
    vector<wstring> folders;
    map<int,motion::Tween> switches;
    motion::Tween highlight,tiles;
    int oldHot=-1;
    double paintTime=0;
    void hover(int id){
        if(hot==id)return;
        oldHot=hot;hot=id;
        highlight.play(motion::now(),0,1,motion::options.panels?135:0);
        motion::frames.request();
    }
    bool animating(double now)const{
        if(scrollY.active(now)||tiles.active(now)||highlight.active(now))return true;
        for(auto& [id,transition]:switches)if(transition.active(now))return true;
        return false;
    }
    static inline const wchar_t* const places[]={ru(L"Домой"),ru(L"Рабочий стол"),ru(L"Загрузки"),ru(L"Документы"),ru(L"Изображения"),ru(L"Музыка"),ru(L"Видео")};
    void init(){
        folders={known(FOLDERID_Profile),known(FOLDERID_Desktop),known(FOLDERID_Downloads),
            known(FOLDERID_Documents),known(FOLDERID_Pictures),known(FOLDERID_Music),known(FOLDERID_Videos)};
        tabs.emplace_back(folders[0]);location=meteo::city;
    }
    void refresh(){
        entries.clear();resetScroll();chosen=-1;failed=false;rebuild=true;
        targets.clear();marked.clear();belowItems.clear();belowPath.clear();
        if(prefs.on[FileColumns]){
            auto up=parentOf(tabs[tab].path);aboveItems.clear();
            above.notify=listing.notify;if(up!=tabs[tab].path){above.start(up);if(!above.notify){bool bad;above.receive(aboveItems,bad);}}
        }
        listing.start(tabs[tab].path);
        if(!listing.loading)failed=true;
        else if(!listing.notify)listing.receive(entries,failed);
    }
    void navigate(wstring path){
        if(path.empty())return;
        auto& t=tabs[tab];
        if(path!=t.path){t.back.push_back(t.path);t.next.clear();t.path=path;}
        if(tool)closeTool();
        filter.clear();refresh();
    }
    // The right column shows what lies in the chosen folder.
    void lookBelow(){
        if(!prefs.on[FileColumns])return;
        wstring want=chosen>=0&&chosen<int(entries.size())&&entries[chosen].directory?pathOf(chosen):L"";
        if(want==belowPath)return;
        belowPath=want;belowItems.clear();below.notify=listing.notify;
        if(want.empty())below.cancel();else{below.start(want);if(!below.notify){bool bad;below.receive(belowItems,bad);}}
    }
    void switchTo(Page p){
        targets.clear();page=p;scroll=0;chosen=hot=oldHot=focus=-1;filter.clear();
        albums.close();
        if(p==AlbumsPage){scrollY.snap(0);albums.start({folders[4],folders[6]},listing.notify,WM_APP+32);}
        if(page==Library&&motion::options.panels)tiles.play(motion::now(),0,1,380);
        else tiles.snap(1);
        if(page==Manager)refresh();
        else clearEntries();
        if(p==WeatherPage)location=meteo::city;
        if(p==Gallery)walls::refresh();
    }
    // Sliders: the page puts them here while it draws.
    enum {IconSlider=845,FileSlider=846,WallTile=3000,WallAway=4000};
    static constexpr int iconSizes[]={0,42,56,76,104};
    vector<pair<Box,int>> bars;
    int sliding=-1;
    float slide(int id,float x)const{
        for(auto& [b,k]:bars)if(k==id)return clamp((x-b.x)/b.w,0.f,1.f);
        return -1;
    }
    void slider(Canvas& c,Box b,int id,float v){
        const float x=b.x+b.w*clamp(v,0.f,1.f),y=b.y+b.h/2;
        c.box(b,b.h/2,fg,.16f);c.box({b.x,b.y,x-b.x,b.h},b.h/2,accent);
        c.dot(x,y+1,9,0,.18f);c.dot(x,y,8.5f+warmth(id),white);c.dot(x,y,8.5f+warmth(id),0,.14f,1);
        targets.push_back({{b.x-10,y-13,b.w+20,26},id});bars.push_back({b,id});
    }
    Thumbs wallThumbs;
    int wallKind=0; // the gallery: everything, built-in, own
    int hit(float x,float y){
        for(auto it=targets.rbegin();it!=targets.rend();++it)if(it->first.has(x,y))return it->second;
        return -1;
    }
    Color fg,muted,accent,card,edge;
    float warmth(int id)const{
        float t=highlight.value(paintTime);
        return id==hot?t:id==oldHot?1-t:0;
    }
    void area(Canvas& c,Box b,int id,bool selected=false){
        targets.push_back({b,id});
        if(selected)c.box(b,7,accent);
        else if(float f=warmth(id);f>0)c.box(b,7,fg,.09f*f);
    }
    void button(Canvas& c,Box b,int id,const wstring& title,bool active=false){
        c.box({b.x,b.y+1,b.w,b.h},8,0,.045);
        c.grad(b,8,prefs.dark?0x51545f:0xffffff,prefs.dark?0x3c3e48:0xf0f2f6,.94,.95);
        c.box(b,8,fg,.095,1);
        if(id>0)area(c,b,id,active);
        c.text(title,b,14,active?white:fg,550,1,id>0?1:.36);
    }
    void field(Canvas& c,Box b,int id,wstring value,wstring placeholder){
        area(c,b,id);
        c.box(b,8,fg,.06);if(focus==id)c.box(b,8,accent,.8,2);
        c.sym(id==24?0xE707:0xE721,{b.x+6,b.y,26,b.h},14,muted);
        const Box line{b.x+36,b.y,b.w-44,b.h};
        if(value.empty())c.text(placeholder,line,14,muted);
        if(focus==id)c.typed(value,line,14,fg,accent);else c.text(value,line,14,fg);
    }
    void paint(Canvas& c,float w,float h,double time=motion::now()){
        paintTime=time;
        targets.clear();bars.clear();
        bool dark=prefs.dark;
        fg=dark?0xf6f7fa:0x181925;muted=dark?0xbec0d1:0x585e71;accent=accentColor();
        card=dark?0x343641:0xffffff;edge=dark?0x454858:0xdbdfe7;
        c.grad({0,0,w,h},0,dark?0x242633:page==Manager?white:0xf6f7fb,
                           dark?0x1c1d26:page==Manager?white:0xeef1f7,1,1,true);
        c.grad({0,0,200,h},0,dark?0x343442:0xe6eaf3,dark?0x232536:0xdde3ef,1,1,true);
        c.rt->PushAxisAlignedClip({0,0,199,h},D2D1_ANTIALIAS_MODE_ALIASED);
        c.glow(8,5,230,258,accent,.17f);
        c.glow(190,h,238,245,0x9267fc,dark?.09f:.065f);
        c.rt->PopAxisAlignedClip();
        c.line(199,0,199,h,1,edge);
        if(page==Manager){fileView(c,w,h);return;}
        if(page==AlbumsPage){albumView(c,w,h);return;}
        c.grad({17,17,37,37},11,0x56c8ff,accent,1,1,true);
        brand(c,22,21,1.27f,white);
        c.text(L"MacDesktop",{65,12,133,30},17,fg,700);
        c.text(wstring(ru(L"Версия "))+version,{65,35,132,21},12,muted,500);
        const wchar_t* sections[]={ru(L"Приложения"),ru(L"Оформление"),ru(L"Погода"),ru(L"Система"),ru(L"Файлы"),ru(L"Анимации"),ru(L"Цвет и заставка"),ru(L"Виджеты"),L"Dynamic Island",ru(L"Док"),ru(L"Панель"),ru(L"Возможности"),ru(L"Темы и звуки"),ru(L"Мониторы")};
        wchar_t glyphs[]={0xe80a,0xe790,0xe706,0xe72e,0xe8b7,0xe768,0xeb9f,0xe8a9,0xe8d6,0xe90e,0xe700,0xe945,0xe771,0xe7f4};
        Color tones[]={0x447ffc,0xa058eb,0xe99418,0x727e95,0x169be5,0xe34f80,0x149f89,0x5b6ee8,0x23232b,0x2f9e5b,0x4b5a73,0xc06a1e,0x8a4fd0,0x3a7d8c};
        static_assert(size(sections)==AlbumsPage&&size(glyphs)==AlbumsPage&&size(tones)==AlbumsPage);
        const float pitch=min(43.f,(h-57-84)/int(AlbumsPage));
        for(int i=0;i<AlbumsPage;i++){
            const float y=80+pitch*i,high=min(38.f,pitch-2),in=y+(high-26)/2;
            area(c,{10,y,180,high},100+i,page==i);
            if(page!=i)c.grad({18,in,26,26},7,tones[i],tones[i],1,.75,true);
            else c.box({18,in,26,26},7,white,.2);
            c.sym(glyphs[i],{18,in,26,26},15,white);
            c.text(sections[i],{53,y,134,high},14,page==i?white:fg,page==i?600:450);
        }
        area(c,{10,h-57,180,40},8);
        c.sym(0xe7e8,{14,h-57,38,40},17,muted);
        c.text(ru(L"Выйти"),{53,h-57,137,40},13.5,fg,500);
        c.text(sections[page],{235,17,w-450,48},26,fg,650);
        float x0=235,width=w-270;
        float row=40;
        auto barStyles=[&](float x,float len,float y,float h){
            for(int j=0;j<5;j++)button(c,{x+len-(j?403.f:467.f)+(j?(j-1)*98:0),y,j?95.f:61.f,h},j?149+j:34,
                j?barNames[j-1]:ru(L"Скрыть"),j?prefs.panel&&prefs.bar==j-1:!prefs.panel);
        };
        auto sizes=[&](float x,float len,float y,float h){
            const wchar_t* names[]={ru(L"Авто"),ru(L"Малые"),ru(L"Средние"),ru(L"Крупные"),ru(L"Огромные")};
            const float step=min(96.f,(len-150)/5);
            for(int j=0;j<5;j++)button(c,{x+len-10-(5-j)*step,y,step-6,h},840+j,names[j],prefs.iconSize==iconSizes[j]);
        };
        auto toggle=[&](int id,float y,const wchar_t* title,bool value){
            area(c,{x0,y,width,row},id);
            c.text(title,{x0+16,y,width-90,row},15,fg,500);
            y+=(row-40)/2;
            auto [it,inserted]=switches.try_emplace(id);
            auto& t=it->second;
            if(inserted||!motion::options.panels)t.snap(value);
            else t.aim(time,value,190);
            float f=t.value(time);
            c.box({x0+width-56,y+9,40,22},11,muted,.45f);
            c.box({x0+width-56,y+9,40,22},11,accent,f);
            c.dot(x0+width-45+18*f,y+21,9.5f,0,.12f);
            c.dot(x0+width-45+18*f,y+20,9,white);
            y+=(row-40)/2;
            if(id!=37&&id!=90&&id!=165)c.line(x0+16,y+39.5f,w-51,y+39.5f,.65f,fg,.095f);
        };
        // Two columns of short switches.
        auto pairs=[&](float x,float len,float y,initializer_list<pair<int,const wchar_t*>> list,initializer_list<bool> state){
            int n=0;auto on=state.begin();
            for(auto [id,title]:list){
                x0=x+(n%2)*len/2;width=len/2;
                area(c,{x0+4,y+n/2*row,width-8,row},id);
                c.text(title,{x0+16,y+n/2*row,width-84,row},14,fg,500);
                auto [it,inserted]=switches.try_emplace(id);
                if(inserted||!motion::options.panels)it->second.snap(*on);else it->second.aim(time,*on,190);
                float f=it->second.value(time),ty=y+n/2*row+(row-22)/2,tx=x0+width-56;
                c.box({tx,ty,40,22},11,muted,.45f);c.box({tx,ty,40,22},11,accent,f);
                c.dot(tx+11+18*f,ty+11,9,white);
                n++;++on;
            }
            x0=235;width=w-270;
        };
        // A titled card with switches from the table of flags. Returns the place below it.
        auto block=[&](const wchar_t* title,float y,initializer_list<Flag> list){
            c.text(title,{239,y,400,28},15,fg,650);y+=30;row=34;
            float high=(list.size()+1)/2*row+12;c.box({235,y,w-270,high},14,card);
            int n=0;
            for(Flag f:list){
                float half=(w-270)/2,cx=235+n%2*half,cy=y+6+n/2*row;n++;
                area(c,{cx+4,cy,half-8,row},600+f);
                c.text(flags[f].title,{cx+16,cy,half-84,row},14,fg,500);
                auto [it,inserted]=switches.try_emplace(600+f);
                if(inserted||!motion::options.panels)it->second.snap(prefs.on[f]);else it->second.aim(time,prefs.on[f],190);
                float v=it->second.value(time),tx=cx+half-56,ty=cy+6;
                c.box({tx,ty,40,22},11,muted,.45f);c.box({tx,ty,40,22},11,accent,v);c.dot(tx+11+18*v,ty+11,9,white);
            }
            return y+high+14;
        };
        if(page==ExtraPage){
            float y=70;
            y=block(ru(L"Файлы и поиск"),y,{SpaceLook,FileColumns,FileInfo,MoneyNet});
            y=block(ru(L"Окна"),y,{WindowKeys,SwitchKey,DimOthers});
            y=block(ru(L"Виджеты и стекло"),y,{QuietCards,GlassLight,StackCards});
            c.text(ru(L"Стопка: виджеты на одном месте. Их листает колёсико, а добавляет правая кнопка на виджете."),{239,y-9,w-278,22},12.5f,muted);y+=18;
            c.text(ru(L"Углы экрана"),{239,y,400,28},15,fg,650);y+=30;c.box({235,y,w-270,80},14,card);
            for(int i=0;i<4;i++){
                float half=(w-270)/2,cx=235+i%2*half,cy=y+6+i/2*34;area(c,{cx+4,cy,half-8,34},800+i);
                c.text(cornerPlaces[i],{cx+16,cy,150,34},14,fg,500);
                c.text(cornerNames[prefs.corner[i]],{cx+150,cy,half-190,34},14,prefs.corner[i]?accent:muted,550,2);c.sym(0xe70d,{cx+half-34,cy,18,34},9,muted);
            }
        }
        if(page==LookPage){
            c.text(ru(L"Готовые темы"),{239,70,400,28},15,fg,650);
            const float len=w-270,tw=(len-36)/4;
            for(int i=0;i<4;i++){
                auto& t=looks[i];Box b{235+i*(tw+12),104,tw,84};area(c,b,820+i);
                c.clipped(b,14,[&]{c.photo(b,landscapes[t.backdrop],dayMinute());if(t.dark)c.box(b,14,0x060818,.45f);});
                c.box({b.x+tw*.18f,b.y+62,tw*.64f,13},6,t.glass?white:t.dark?0x22232c:0xf2f3f7,t.glass?.42f:.95f);
                for(int j=0;j<4;j++)c.box({b.x+tw*.18f+6+j*13,b.y+64.5f,8,8},2.5f,accents[(t.accent+j)%6]);
                bool on=prefs.dark==t.dark&&prefs.glass==t.glass&&prefs.bar==t.bar&&prefs.accent==t.accent&&prefs.backdrop==t.backdrop;
                c.box({b.x-(on?2.f:0),b.y-(on?2.f:0),b.w+(on?4.f:0),b.h+(on?4.f:0)},on?16:14,on?accent:fg,on?1:.15f,on?2.5f:1);
                c.text(t.name,{b.x,b.y+88,tw,24},13.5f,fg,550,1);
            }
            float y=226;
            y=block(ru(L"Фон и цвет"),y,{WeatherWall,DailyWall,LiveWall,MovingWall,WallAccent,EveningDark});
            y=block(ru(L"Звуки и игры"),y,{UiSounds,GameMode});
            c.text(ru(L"Живой фон и звуки замирают в игре. Свои звуки: файлы open, close, tap, notice, shutter, trash.wav в папке."),{239,y-8,len-8,24},12.5f,muted);
            y+=24;const float bw=(len-20)/3;
            button(c,{235,y,bw,36},825,ru(L"Сохранить настройки…"));button(c,{235+bw+10,y,bw,36},826,ru(L"Вернуть из файла…"));button(c,{235+2*bw+20,y,bw,36},827,ru(L"Папка звуков"));
        }
        if(page==ScreensPage){
            const float len=w-270;const auto all=screen::units();
            // The monitors as they stand on the table.
            RECT r{};for(auto& u:all){RECT one{u.at.x,u.at.y,u.at.x+u.at.w,u.at.y+u.at.h};UnionRect(&r,&r,&one);}
            const float k=min((len-32)/max(1L,r.right-r.left),108.f/max(1L,r.bottom-r.top)),left=235+(len-k*(r.right-r.left))/2;
            for(size_t i=0;i<all.size();i++){
                auto& p=all[i].at;Box b{left+(p.x-r.left)*k+2,76+(p.y-r.top)*k+2,p.w*k-4,p.h*k-4};const bool here=screen::second?p==screen::here:all[i].main;
                c.box(b,9,here?accent:card);c.box(b,9,fg,.16f,1);
                c.text(to_wstring(i+1),{b.x,b.y,b.w,b.h},min(30.f,b.h*.5f),here?white:fg,650,1);
            }
            float y=200;
            const wchar_t* names[]={ru(L"Свои виджеты"),ru(L"Свой фон"),ru(L"Свои док и панель")};
            for(size_t i=1;i<all.size()&&i<4;i++){
                const int own=screen::own(all[i].key);
                c.text(ru(L"Монитор ")+to_wstring(i+1)+L"  •  "+to_wstring(all[i].at.w)+L" × "+to_wstring(all[i].at.h),{239,y,len-8,28},15,fg,650);y+=30;
                c.box({235,y,len,46},14,card);
                for(int j=0;j<screen::OwnKinds;j++){
                    const int id=900+int(i-1)*screen::OwnKinds+j;const float cw=len/3,cx=235+j*cw;const bool on=own>>j&1;
                    area(c,{cx+4,y+6,cw-8,34},id);c.text(names[j],{cx+16,y+6,cw-78,34},14,fg,500);
                    auto [it,inserted]=switches.try_emplace(id);
                    if(inserted||!motion::options.panels)it->second.snap(on);else it->second.aim(time,on,190);
                    const float f=it->second.value(time),tx=cx+cw-54,ty=y+12;
                    c.box({tx,ty,40,22},11,muted,.45f);c.box({tx,ty,40,22},11,accent,f);c.dot(tx+11+18*f,ty+11,9,white);
                }
                y+=58;
            }
            paragraph(c,all.size()>1?ru(L"Выключено: всё как на главном мониторе. Включено: меняйте прямо на том мониторе, остальные не изменятся."):
                ru(L"Подключён один монитор. Когда их несколько, здесь можно сделать каждый со своими виджетами, фоном и доком."),{239,y-4,len-8,44},13,muted);
            block(ru(L"Общее"),y+44,{AllScreens});
        }
        if(page==Library){
            field(c,{w-232,27,201,33},23,filter,ru(L"Поиск"));
            c.grad({233,89,w-266,h-124},18,dark?0x373a4c:white,dark?0x282a36:0xfafcff,1,1,true);
            c.box({233,89,w-266,h-124},18,fg,.09,1);
            float step=(w-290)/6;
            float row=(h-152)/4;
            int n=0;
            for(int i=0;i<Count;i++){
                if(!filter.empty()&&!StrStrIW(names[i],filter.c_str()))continue;
                float x=245+step*(n%6),y=102+row*(n/6);
                area(c,{x+1,y+2,step-2,row-4},200+i);
                float d=min({56.f,row-33,step-22});
                float wave=motion::pop((tiles.progress(time)-.032f*(n%6+n/6*2))/.645f);
                float size=d*(.68f+.32f*wave+.11f*warmth(200+i));
                float dy=13*(1-wave)-3*warmth(200+i);
                icon(c,i,x+(step-size)*.5,y+(row-size-22)/2+dy,size);
                c.text(names[i],{x+1,y+(row+d-20)/2+dy*.5f,step-2,27},12,fg,500,1);
                n++;
            }
            if(!n)c.text(ru(L"Ничего не найдено"),{240,160,w-280,48},16,muted,400,1);
        }else if(page==Appearance){
            float x=235,len=w-270;
            c.box({x,80,len,104},14,card);
            button(c,{w-217,24,182,34},106,ru(L"Цвет и заставка"));
            c.text(ru(L"Стиль"),{x+16,80,128,52},15,fg,500);
            button(c,{x+len-344,90,126,32},25,L"Liquid Glass",prefs.glass);
            button(c,{x+len-212,90,124,32},26,ru(L"Матовый"),!prefs.glass);
            button(c,{x+len-82,90,68,32},27,prefs.dark?ru(L"Тёмный"):ru(L"Светлый"),prefs.dark);
            c.text(ru(L"Положение дока"),{x+16,132,138,52},15,fg,500);
            for(int j=0;j<3;j++)button(c,{x+len-305+j*99,142,93,32},30+j,
                j==0?ru(L"Снизу"):j==1?ru(L"Справа"):ru(L"Слева"),prefs.side==j);
            c.box({x,201,len,288},14,card);
            row=31.4f;
            auto at=[&](int n){return 203+n*row;};
            c.text(ru(L"Значки дока"),{x+16,at(0),124,row},15,fg,500);sizes(x,len,at(0)+2,27);
            c.line(x+16,at(1)-.5f,w-51,at(1)-.5f,.65f,fg,.095f);
            toggle(33,at(1),ru(L"Увеличение при наведении"),prefs.zoom);
            c.text(ru(L"Панель"),{x+16,at(2),70,row},15,fg,500);
            c.line(x+16,at(3)-.5f,w-51,at(3)-.5f,.65f,fg,.095f);
            barStyles(x,len,at(2)+2,27);
            toggle(35,at(3),ru(L"Виджеты рабочего стола"),prefs.widgets);
            toggle(36,at(4),ru(L"Скрывать панель задач Windows"),prefs.hideTask);
            toggle(2,at(5),ru(L"Скрывать интерфейс в полноэкранном режиме"),prefs.hideFull);
            toggle(161,at(6),ru(L"Меню MacDesktop по клавише Win"),prefs.startMenu);
            toggle(162,at(7),ru(L"Экран MacDesktop после Win+L"),prefs.lockScreen);
            toggle(37,at(8),ru(L"Автоскрытие дока"),prefs.autoHide);
            button(c,{x,505,130,34},4,ru(L"Сбросить"));
            button(c,{x+144,505,124,34},105,ru(L"Анимации"));
            button(c,{x+len-196,505,196,34},38,ru(L"Показать экран часов"));
        }else if(page==Animation){
            const auto& m=motion::options;
            float x=x0,len=width;
            c.box({x,80,len,109},14,card);
            c.text(ru(L"Скорость"),{x+16,82,145,50},15,fg,500);
            c.text(ru(L"Лимит кадров"),{x+16,135,145,50},15,fg,500);
            const wchar_t* speeds[]={ru(L"Плавно"),ru(L"Обычно"),ru(L"Быстро")};
            for(int j=0;j<3;j++){
                button(c,{x+len-309+j*99,91,92,32},80+j,speeds[j],m.speed==j);
                button(c,{x+len-309+j*99,144,92,32},83+j,to_wstring(60<<j)+ru(L" Гц"),m.limit==(60<<j));
            }
            c.box({x,205,len,213},14,card);
            toggle(86,211,ru(L"Появление и движение дока"),m.dock);
            toggle(87,251,ru(L"Подпрыгивание при запуске"),m.launch);
            toggle(88,291,ru(L"Виджеты, панель и заставка"),m.desktop);
            toggle(89,331,ru(L"Переходы в окне и переключатели"),m.panels);
            toggle(90,371,ru(L"Сворачивание в док и восстановление"),m.fold);
            c.text(ru(L"От батареи действует ограничение до 60 кадров в секунду."),
                   {x+4,426,len-8,30},13,muted);
            button(c,{x,477,128,36},91,ru(L"Сбросить"));
            button(c,{x+137,477,min(190.f,len-368),36},94,ru(L"Показать «hello»"));
            button(c,{x+len-222,477,222,36},92,ru(L"Повторить появление"));
        }else if(page==Gallery){
            const float x=235,len=w-270;
            button(c,{w-245,22,210,36},147,wstring(ru(L"Панель: "))+barNames[prefs.bar]);
            c.text(ru(L"Акцентный цвет"),{x,70,180,40},16,fg,600);
            for(int j=0;j<6;j++){
                float cx=x+206+j*46;
                targets.push_back({{cx-20,70,40,40},120+j});
                c.dot(cx,90,j==prefs.accent?13:12+warmth(120+j)*2,accents[j]);
                if(j==prefs.accent){c.dot(cx,90,17,accents[j],1,2);c.sym(0xe73e,{cx-14,76,28,28},12,white);}
            }
            c.text(ru(L"Фон стола"),{x,116,len-430,35},16,fg,600);
            button(c,{x+len-420,116,136,34},166,ru(L"По времени дня"),prefs.daylight);
            button(c,{x+len-278,116,118,34},167,ru(L"Постоянный"),!prefs.daylight);
            button(c,{x+len-148,116,148,34},160,prefs.wall?ru(L"Фон включён"):ru(L"Фон выключен"),prefs.wall);
            const wchar_t* kinds[]={ru(L"Все"),ru(L"Встроенные"),ru(L"Мои")};
            for(int j=0;j<3;j++)button(c,{x+j*104,162,98,32},850+j,kinds[j],wallKind==j);
            if(prefs.wallHidden)button(c,{x+len-330,162,172,32},854,ru(L"Вернуть встроенные"));
            button(c,{x+len-148,162,148,32},853,ru(L"Добавить…"),true);
            // Built-in pictures first, then the user's own ones, the newest in front.
            vector<int> tiles;
            if(wallKind<2)for(int i=0;i<3;i++)if(!(prefs.wallHidden>>i&1))tiles.push_back(i);
            if(wallKind!=1)for(int i=0;i<int(walls::list.size());i++)tiles.push_back(3+i);
            const int cols=w>1300?6:w>1060?5:4;
            const float gap=14,tw=(len-gap*(cols-1))/cols,th=tw*.6f,dy=th+34,top=206,low=h-104;
            columns=cols;rows=max(1,int((low-top+14)/dy));maxScroll=max(0,(int(tiles.size())+cols-1)/cols-rows);scroll=clamp(scroll,0,maxScroll);
            if(scrollY.to!=scroll||!motion::options.panels)scrollY.snap(float(scroll));
            const float pos=clamp(scrollY.value(paintTime),0.f,float(maxScroll));
            c.rt->PushAxisAlignedClip({x-5,top-5,x+len+5,low},D2D1_ANTIALIAS_MODE_ALIASED);
            for(int n=int(pos)*cols;n<int(tiles.size());n++){
                const int id=tiles[n];Box b{x+n%cols*(tw+gap),top+(n/cols-pos)*dy,tw,th};
                if(b.y>=low)break;
                const auto own=id>2?&walls::list[id-3]:nullptr;
                const bool on=own?prefs.backdrop==3&&Canvas::ownName==own->name:prefs.backdrop==id;
                // What is scrolled away or cut off must not take clicks.
                auto reach=[&](Box r,int what){const float y=max(r.y,top),end=min(r.y+r.h,low);if(end-y>6)targets.push_back({{r.x,y,r.w,end-y},what});};
                reach(b,WallTile+id);
                const bool over=hot==WallTile+id||hot==WallAway+id;
                c.clipped(b,12,[&]{
                    if(own){
                        auto path=walls::path(own->name);if(exists(path+L".png"))path+=L".png";
                        auto pic=wallThumbs.get(path,256);c.box(b,0,fg,.08f);
                        if(pic&&pic->w)drawPicture(c,*pic,b,true);
                    }else c.photo(b,landscapes[id],dayMinute());
                    if(over)c.box(b,0,white,.10f);
                });
                if(on)c.box({b.x-3,b.y-3,b.w+6,b.h+6},15,accent,1,2.5f);
                if(own&&own->moving){c.dot(b.x+17,b.y+b.h-17,11,0,.55f);c.sym(0xe768,{b.x+6,b.y+b.h-28,23,22},10,white);}
                if(over){
                    Box away{b.x+b.w-28,b.y+5,23,23};reach(away,WallAway+id);
                    c.dot(away.x+11.5f,away.y+11.5f,11,0,hot==WallAway+id?.85f:.55f);c.sym(0xe711,away,9,white);
                }
                c.text(!own?scenery[id]:own->moving?ru(L"Живые"):ru(L"Мои"),{b.x,b.y+th+3,tw,24},13,on?fg:muted,on?600:500,1);
            }
            c.rt->PopAxisAlignedClip();
            if(tiles.empty())c.text(ru(L"Нажмите «Добавить…» и выберите картинку, GIF или видео."),{x,top,len,120},15,muted,500,1);
            if(maxScroll){const float track=low-top-14,part=float(rows)/(maxScroll+rows);c.box({x+len+8,top+track*(1-part)*pos/maxScroll,4,track*part},2,muted,.6f);}
            c.text(ru(L"Подойдут JPG, PNG, WebP, GIF, MP4 и WebM. Живые обои без звука и замирают, когда стол закрыт."),{x+4,h-98,len-8,26},12.5f,muted);
            button(c,{x,h-64,218,36},107,ru(L"Расставить виджеты"));
            button(c,{x+232,h-64,232,36},600+MovingWall,ru(L"Живые обои двигаются"),prefs.on[MovingWall]);
        }else if(page==WidgetsPage){
            const float x=235,len=w-270;
            float mw=min(430.f,len*.55f);mapK=mw/plan.sw;
            desk={x,80,mw,min(270.f,plan.sh*mapK)};
            c.shadow(desk,14,.22f);
            c.clipped(desk,14,[&]{
                c.photo(desk,landscapes[wallNow()],dayMinute());
                if(prefs.panel)c.box({desk.x,desk.y,desk.w,max(4.f,plan.top*mapK*.7f)},0,0,.62f);
                float strip=desk.w*.62f;
                c.box({desk.x+(desk.w-strip)/2,desk.y+desk.h-17,strip,13},5,white,.38f);
                for(int i=0;i<WidgetKinds;i++)if(prefs.widgets&&widgetShown(i)){
                    float k=mapK*plan.k*widgetGrow(i),vw=widgetWide[i]?378:180;
                    Box b{desk.x+plan.x[i]*mapK+12*k,desk.y+plan.y[i]*mapK+12*k,vw*k,180*k};
                    {Transform tr(c,at(b.x,b.y,k));widget(c,i);}
                    float f=plan.held==i?1:warmth(660+i);
                    if(f>0)c.box({b.x-2,b.y-2,b.w+4,b.h+4},29*k+2,accent,f,2);
                    targets.push_back({b,660+i});
                }
            });
            c.box(desk,14,fg,.14f,1);
            c.text(!prefs.widgets?ru(L"Виджеты выключены."):plan.changed?ru(L"Расположение изменено. Нажмите «Сохранить»."):
                ru(L"Перетащите виджет мышью."),{x+4,desk.y+desk.h+8,mw,26},13,plan.changed?accent:muted,plan.changed?600:450);
            const float side=len-mw-20,sx=x+mw+20,half=(side-10)/2;
            c.box({sx,80,side,88},14,card);
            x0=sx;width=side;
            toggle(35,82,ru(L"Виджеты"),prefs.widgets);
            paragraph(c,ru(L"Правая кнопка на виджете: размер, замена и настройки."),{sx+16,126,side-32,40},13,muted);
            button(c,{sx,204,half,36},plan.changed?183:0,ru(L"Сохранить"),plan.changed);
            button(c,{sx+half+10,204,half,36},plan.changed?184:0,ru(L"Отменить"));
            button(c,{sx,248,half,36},186,ru(L"Сбросить"));
            button(c,{sx+half+10,248,half,36},prefs.widgets?185:0,ru(L"На самом столе"));
            x0=x;width=len;
            float y=desk.y+desk.h+42;row=33;
            c.box({x,y,len,row*5+14},14,card);
            for(int i=0,n=0;i<WidgetKinds;i++){
                if(i==BatteryW&&!batteryHere())continue;
                float cw=len/3,cx=x+n%3*cw,cy=y+7+n/3*row;n++;
                area(c,{cx+4,cy,cw-8,row},640+i);
                c.text(widgetNames[i],{cx+16,cy,cw-78,row},14,fg,500);
                auto [it,inserted]=switches.try_emplace(640+i);
                if(inserted||!motion::options.panels)it->second.snap(prefs.widgetOn[i]);else it->second.aim(time,prefs.widgetOn[i],190);
                float f=it->second.value(time),tx=cx+cw-54,ty=cy+(row-22)/2;
                c.box({tx,ty,40,22},11,muted,.45f);c.box({tx,ty,40,22},11,accent,f);c.dot(tx+11+18*f,ty+11,9,white);
            }
            c.text(ru(L"Курс валют берётся из интернета, пока этот виджет включён."),{x+4,y+row*5+18,len-8,26},13,muted);
        }else if(page==IslandPage){
            const float x=235,len=w-270;
            Box view{x,80,len,96};
            c.grad(view,14,0x5d7fe0,0x3a2a76,1,1,true);
            c.clipped(view,14,[&]{
                float mid=x+len/2,y=view.y+(barFlat()?0:12),h=26;
                if(prefs.panel){
                    if(prefs.bar==3){c.box({x+14,y,len*.29f,h},13,0);c.box({x+len*.71f-14,y,len*.29f,h},13,0);}
                    else if(prefs.bar)c.box({x,y,len,h},0,0,prefs.bar==1?1:.26f);
                    else c.box({x+14,y,len-28,h},13,0);
                }
                bool music=prefs.capsule!=2;float iw=music?172:92;
                if(prefs.panel||prefs.solo){
                    c.box({mid-iw/2,y-(barFlat()?10:0),iw,h+(barFlat()?12:0)},barFlat()?10:13,0);
                    if(!barFlat())c.box({mid-iw/2,y,iw,h},13,white,.2f,1);
                    if(music){c.grad({mid-iw/2+7,y+5,16,16},4,0xff747b,0x9d2451);c.text(ru(L"Музыка"),{mid-iw/2+31,y,90,h},12,white,600);
                        for(int j=0;j<5;j++){float d=j%2?6:3;c.line(mid+iw/2-28+j*4,y+13-d,mid+iw/2-28+j*4,y+13+d,2,0xff91ab);}}
                    else{c.sym(0xe916,{mid-iw/2+6,y+3,22,20},13,0xffaa39);c.text(L"04:59",{mid-iw/2+28,y,56,h},12,white,600,1);}
                    if(prefs.satellite&&music){c.dot(mid+iw/2+20,y+13,13,0);c.text(L"5°",{mid+iw/2+8,y+3,26,20},11,white,650,1);}
                }
                c.text(prefs.islandFull?ru(L"В полноэкранной программе капсула остаётся"):ru(L"В полноэкранной программе капсула прячется"),
                    {x,view.y+54,len,30},13,white,500,1,.9f);
            });
            c.box({x,190,len,104},14,card);
            c.text(ru(L"Показывать"),{x+16,190,110,52},15,fg,500);
            const wchar_t* mode[]={ru(L"Всегда"),ru(L"При событиях"),ru(L"Только таймер")};
            for(int j=0;j<3;j++)button(c,{x+len-398+j*129,200,126,32},170+j,mode[j],prefs.capsule==j);
            c.text(ru(L"Панель"),{x+16,242,70,52},15,fg,500);
            barStyles(x,len,252,32);
            c.box({x,308,len,188},14,card);row=36;
            auto flag=[&](Flag f){return pair<int,const wchar_t*>{600+f,flags[f].title};};
            pairs(x,len,312,{{163,ru(L"Видна без панели")},{164,ru(L"Поверх полного экрана")},{165,ru(L"Второй кружок")},flag(TimerSound),
                flag(SeePrivacy),flag(SeeKeys),flag(SeeDownloads),flag(NetSpeed),flag(CoverTone)},
                {prefs.solo,prefs.islandFull,prefs.satellite,prefs.on[TimerSound],prefs.on[SeePrivacy],prefs.on[SeeKeys],
                prefs.on[SeeDownloads],prefs.on[NetSpeed],prefs.on[CoverTone]});
            c.text(ru(L"Поверх игры капсула может немного снизить частоту кадров."),{x+4,504,len-204,34},13,muted);
            button(c,{x+len-190,504,190,34},146,ru(L"Открыть таймер"));
        }else if(page==DockPage){
            const float x=235,len=w-270;
            c.box({x,72,len,92},14,card);
            c.text(ru(L"Размер значков"),{x+16,76,150,40},15,fg,600);
            const int px=lround(layout.base56);
            slider(c,{x+170,93,len-262,6},IconSlider,(px-32)/96.f);
            c.text(to_wstring(px)+L" px",{x+len-76,76,62,40},14,fg,600,2);
            sizes(x,len,122,30);
            c.box({x,176,len,120},14,card);row=36;
            auto flag=[&](Flag f){return pair<int,const wchar_t*>{600+f,flags[f].title};};
            pairs(x,len,182,{flag(DockPeek),flag(DockWheel),flag(DockBadges),flag(UseExplorer),flag(DockGroups),flag(DockSets)},
                {prefs.on[DockPeek],prefs.on[DockWheel],prefs.on[DockBadges],prefs.on[UseExplorer],prefs.on[DockGroups],prefs.on[DockSets]});
            c.box({x,308,len,98},14,card);
            c.text(ru(L"Перетащите программу или ярлык на док. Или нажмите правой кнопкой на программу в меню Win."),{x+16,312,len-32,38},13,muted);
            button(c,{x+16,356,196,36},pins.size()<mostPins?195:0,ru(L"Выбрать программу…"));
            c.text(ru(L"Закреплено: ")+to_wstring(pins.size())+ru(L" из ")+to_wstring(mostPins),{x+228,356,len-244,36},14,fg,500);
            c.box({x,418,len,56},14,card);
            c.text(ru(L"Набор значков"),{x+16,418,140,56},15,fg,600);
            if(prefs.on[DockSets])for(int j=0;j<3;j++)button(c,{x+len-370+j*120,428,112,36},196+j,setNames[j],prefs.dockSet==j);
            else c.text(ru(L"Сначала включите «Наборы значков»"),{x+160,418,len-176,56},13,muted,400,2);
            button(c,{x,488,240,36},199,ru(L"Вернуть обычные значки"));
        }else if(page==BarPage){
            const float x=235,len=w-270;
            c.box({x,80,len,52},14,card);
            c.text(ru(L"Вид"),{x+16,80,60,52},15,fg,500);barStyles(x,len,90,32);
            c.box({x,142,len,188},14,card);row=36;
            auto flag=[&](Flag f){return pair<int,const wchar_t*>{600+f,flags[f].title};};
            pairs(x,len,146,{flag(BarSearch),flag(BarSound),flag(BarNet),flag(BarBlue),flag(BarLang),flag(BarLoad),flag(BarPercent),flag(BarZone),flag(BarTray)},
                {prefs.on[BarSearch],prefs.on[BarSound],prefs.on[BarNet],prefs.on[BarBlue],prefs.on[BarLang],prefs.on[BarLoad],
                prefs.on[BarPercent],prefs.on[BarZone],prefs.on[BarTray]});
            c.text(ru(L"Bluetooth и заряд появляются, только если они есть в компьютере. Город выбирается в календаре."),{x+4,334,len-8,24},13,muted);
            c.text(ru(L"Первый значок"),{x,360,len,34},16,fg,600);
            c.box({x,396,len,64},14,card);
            for(int j=0;j<6;j++){
                Box b{x+16+j*52,407,44,42};area(c,b,174+j,prefs.logo==j);
                if(j==5&&!logoPicture)c.sym(0xe8b9,b,19,prefs.logo==j?white:fg);
                else barLogo(c,b.x+11,b.y+10,j,prefs.logo==j?white:fg);
            }
            c.text(ru(L"Последняя кнопка ставит вашу картинку"),{x+340,396,len-356,64},13,muted,400,2);
            c.text(ru(L"Плитки пункта управления переставляются мышью прямо в нём."),{x+4,474,len-250,36},13,muted);
            button(c,{x+len-230,474,230,36},173,ru(L"Вернуть порядок плиток"));
        }else if(page==WeatherPage){
            const float x=235,len=w-270;
            c.box({x,80,len,146},14,card);
            c.text(meteo::asking?ru(L"В каком вы городе?"):ru(L"Место"),{x+18,86,len-200,34},16,fg,600);
            if(!meteo::city.empty())button(c,{w-185,24,150,34},39,ru(L"Вернуть часы"));
            field(c,{x+18,124,len-316,38},24,location,ru(L"Введите город"));
            button(c,{x+len-288,124,106,38},location.size()>=2?40:0,ru(L"Найти"),location.size()>=2);
            button(c,{x+len-172,124,154,38},meteo::locating?0:48,meteo::locating?ru(L"Определяю…"):ru(L"Моё место"));
            c.text(meteo::asking?ru(L"Windows не сообщила, где вы. Введите город, и погода появится."):
                ru(L"Open-Meteo получит название города или место с точностью около 1 км."),{x+18,172,len-36,40},13,muted);
            bool nothing=!meteo::searching&&meteo::found.empty()&&!meteo::searched.empty();
            if(meteo::searching||nothing||!meteo::found.empty()){
                c.text(meteo::searching?ru(L"Ищу…"):nothing?ru(L"Ничего не нашлось. Проверьте название и интернет."):
                    meteo::similar?ru(L"Точного совпадения нет. Возможно, это:"):ru(L"Выберите место"),{x+4,236,len-8,30},14,muted,550);
                if(!meteo::searching&&!nothing){
                    int n=int(meteo::found.size());
                    c.box({x,270,len,n*44.f+8},14,card);
                    for(int i=0;i<n;i++){
                        Box b{x+4,274+44.f*i,len-8,44};area(c,b,50+i);
                        c.sym(0xe707,{b.x+8,b.y,32,44},16,accent);
                        c.text(meteo::found[i].name,{b.x+48,b.y,b.w*.4f-48,44},15,fg,600);
                        c.text(meteo::found[i].region,{b.x+b.w*.4f,b.y,b.w*.6f-16,44},13,muted,450,2);
                    }
                }
            }else if(meteo::city.empty()){
                meteo::sky(c,{x,246,len,110},x+68,297,0,today.wHour<6||today.wHour>=20);
                c.text(ru(L"Погода выключена"),{x+138,264,len-160,32},18,white,600);
                c.text(ru(L"На виджете сейчас часы"),{x+138,296,len-160,30},14,white,450,0,.85f);
            }else meteo::forecast(c,{x,246,len,224});
            c.text(ru(L"Данные погоды: Open-Meteo. Названия городов: GeoNames."),{x+4,h-58,len-8,28},12.5f,muted);
        }else if(page==Protection){
            float x=235,len=w-270,l=(len-42)/2;
            c.text(wstring(ru(L"Версия "))+version+(installed()?ru(L"   •   Установлена"):ru(L"   •   Переносная")),
                {x,75,len,25},14,muted);
            c.box({x,116,len,155},14,card);
            button(c,{x+14,130,l,36},!installed()?10:0,ru(L"Установить / обновить"));
            button(c,{x+28+l,130,l,36},!installed()&&exists(root+L"\\previous.exe")?11:0,ru(L"Вернуть прошлую версию"));
            button(c,{x+14,176,l,36},exists(guard)&&exists(app)&&startup()!=-1?3:0,
                   startup()==1?ru(L"Отключить автозапуск"):ru(L"Включить автозапуск"));
            button(c,{x+28+l,176,l,36},!installed()&&exists(app)?12:0,ru(L"Удалить установку"));
            c.text(ru(L"Управление установкой доступно из переносной копии."),
                   {x+15,219,len-26,44},13,muted);
            c.text(ru(L"Защита от сбоев"),{x,290,len,39},18,fg,600);
            c.box({x,343,len,145},14,card);
            c.text(ru(L"Для аварийного выхода удерживайте Ctrl + Alt + Shift + W три секунды."),
                   {x+15,346,len-30,42},14,fg);
            button(c,{x+14,391,l,36},6,ru(L"Имитировать вылет"));
            button(c,{x+28+l,391,l,36},7,ru(L"Имитировать зависание"));
            button(c,{x+14,437,l,36},5,ru(L"Открыть логи"));
            button(c,{x+28+l,437,l,36},9,ru(L"Выйти и убрать автозапуск"));
            c.box({x,505,len,62},14,card);c.sym(0xe774,{x+12,505,34,62},18,accent);
            c.text(ru(L"Язык"),{x+54,512,l-60,26},15,fg,600);
            c.text(ru(L"Язык сменится, и MacDesktop откроется заново."),{x+54,535,l-44,22},12,muted);
            button(c,{x+28+l,518,l,36},168,langNames[language()]);
        }
    }
    void fileView(Canvas& c,float w,float h){
        c.text(ru(L"Избранное"),{20,17,166,26},13,muted,600);
        wchar_t glyphs[]={0xe80f,0xe7f4,0xe896,0xe8a5,0xeb9f,0xe8d6,0xe8b2};
        auto& t=tabs[tab];
        for(int j=0;j<7;j++){
            float y=52+37*j;
            bool selected=t.path==folders[j];
            area(c,{11,y,178,34},300+j,selected);
            c.sym(glyphs[j],{17,y,32,34},16,selected?white:accent);
            c.text(places[j],{54,y,128,34},14,selected?white:fg,500);
        }
        c.text(ru(L"Метки"),{20,318,60,26},13,muted,600);
        for(int j=0;j<int(size(tagColors));j++){
            float x=27+j*27;targets.push_back({{x-12,344,26,28},910+j});
            c.dot(x,358,8+warmth(910+j),tagColors[j]);if(tagOnly==j)c.dot(x,358,12,fg,.7f,1.6f);
        }
        button(c,{12,h-95,176,33},101,ru(L"Настройки"));
        button(c,{12,h-52,176,33},41,ru(L"В Проводнике"));
        if(tool){toolView(c,w,h);return;}
        c.box({200,0,w-200,98},0,fg,.035);
        auto tool=[&](float x,int id,wchar_t ch,bool enabled=true){
            if(enabled)area(c,{x,12,34,34},id);
            c.sym(ch,{x,12,34,34},16,fg,enabled?.85:.22);
        };
        tool(209,42,0xe76b,!t.back.empty());tool(245,43,0xe76c,!t.next.empty());tool(281,44,0xe74a);
        c.text(leaf(t.path),{328,4,w-695,50},17,fg,600);tool(w-347,48,0xe712);
        tool(w-307,45,list?0xe80a:0xea37);tool(w-267,46,0xe72c);
        field(c,{w-218,12,201,33},23,filter,ru(L"Поиск в папке"));
        float step=(w-242)/tabs.size();
        c.line(200,58,w,58,1,edge);c.line(200,97,w,97,1,edge);
        for(int i=0;i<int(tabs.size());i++){
            float x=201+step*i;
            c.box({x,59,step-1,38},0,i==tab?card:fg,i==tab?1:.055);
            area(c,{x,59,step-1,38},330+i);
            c.text(leaf(tabs[i].path),{x+12,59,step-33,38},13.5,fg,500,1);
            if(tabs.size()>1){area(c,{x+step-26,66,22,22},350+i);c.sym(0xe711,{x+step-26,66,22,22},10,fg,.7);}
            c.line(x+step-1,59,x+step-1,96,1,edge);
        }
        if(tabs.size()<6){area(c,{w-39,60,36,35},47);c.sym(0xe710,{w-39,60,36,35},15,fg);}
        const bool sides=prefs.on[FileColumns],info=prefs.on[FileInfo]&&!sides,rowsOnly=list||sides;
        const float fs=float(prefs.fileSize);
        const float lx=sides?391:201,rw=sides||info?w-230:w,room=rw-lx-23;
        int cols=rowsOnly?1:max(1,int(room/(fs+42)));
        float dx=room/cols,dy=rowsOnly?39:fs+45;
        if(sides)sideColumn(c,{201,98,189,h-137},aboveItems,leaf(t.path),700);
        if(sides||info)sidePanel(c,{rw,98,w-rw,h-137});
        const bool list=rowsOnly;
        index();
        if(columns!=cols||rows!=max(1,int((h-150)/dy)))revealChosen=chosen>=0;
        columns=cols;rows=max(1,int((h-150)/dy));
        maxScroll=max(0,int((view.size()+cols-1)/cols)-rows);
        if(revealChosen){
            int row=chosenRow();
            if(row>=0)scroll=clamp(scroll,row-rows+1,row);
            else chosen=-1;
            revealChosen=false;
        }
        scroll=clamp(scroll,0,maxScroll);
        if(scrollY.to!=scroll||!motion::options.panels)scrollY.snap(float(scroll));
        float pos=clamp(scrollY.value(paintTime),0.f,float(maxScroll));
        c.rt->PushAxisAlignedClip({lx,98,rw,h-39},D2D1_ANTIALIAS_MODE_ALIASED);
        for(int n=int(pos)*cols;n<int(view.size());n++){
            int i=view[n];auto& item=entries[i];
            const bool lit=i==chosen||marked.count(i);
            float x=lx+10+n%cols*dx,y=109+(n/cols-pos)*dy;
            if(y>=h-39)break;
            Box b{x,y,dx-3,min(dy-3,h-39-y)};
            area(c,b,1000+i,lit);
            // Clip the hit rectangles too. A sliding row must never cover the tab strip.
            auto& hit=targets.back().first;
            if(y<98){hit.h=max(0.f,hit.h+y-98);hit.y=98;}
            float d=list?31:fs;
            float ax=list?x+8:x+(dx-d)*.5f,ay=y+3;
            if(item.directory){
                Transform tr(c,at(ax,ay,d/56));folderIcon(c,false);
            }else{
                float f=d/56;
                Transform tr(c,at(ax,ay,f));
                c.box({9,5,38,49},4,0,.12);
                c.grad({9,3,38,49},4,white,0xe1e8f5);
                c.box({9,3,38,49},4,0x8ca3b6,.42,1);
                for(int j=0;j<3;j++)c.line(16,13+j*5,37,13+j*5,2,0xbaC6d8);
                auto dot=item.name.find_last_of(L'.');
                wstring ext=dot==wstring::npos||dot==0?L"":item.name.substr(dot+1,4);
                CharUpperBuffW(ext.data(),ext.size());
                if(!ext.empty()){
                    Color shade=ext==L"PDF"?0xde4652:ext==L"PNG"||ext==L"JPG"?0x8259d8:ext==L"ZIP"?0xd48228:0x247ddd;
                    c.box({5,30,40,16},3,shade);
                    if(!list)c.text(ext,{5,30,40,16},10,white,700,1);
                }
            }
            if(list){
                c.text(item.sizeText(),{x+dx-144,y,125,36},13,lit?white:muted,400,2);
                c.line(x+48,y+37,x+dx-16,y+37,.6,fg,.10);
            }
            c.text(item.name,list?Box{x+49,y,dx-205,36}:Box{x+3,y+fs+3,dx-9,27},
                   13.5,lit?white:fg,500,list?0:1);
            if(int mark=tags.all.empty()?-1:tags.of(pathOf(i));mark>=0)c.dot(list?x+40:x+(dx+fs)/2-7,list?y+28:y+fs-7,5,tagColors[mark]);
        }
        c.rt->PopAxisAlignedClip();
        if(maxScroll){
            float track=h-148,thumb=max(25.f,track*rows/(maxScroll+rows));
            c.box({rw-8,105+(track-thumb)*pos/maxScroll,4,thumb},2,muted,.6);
        }
        if(view.empty())c.text(listing.loading?ru(L"Чтение папки…"):failed?ru(L"Не удалось открыть папку"):filter.empty()&&tagOnly<0?ru(L"Папка пуста"):ru(L"Ничего не найдено"),
            {lx,180,rw-lx,70},17,muted,400,1);
        c.line(200,h-39,w,h-39,1,edge);c.sym(0xe8b7,{209,h-39,32,39},16,accent);
        wstring path=t.path;
        for(size_t p=0;(p=path.find(L"\\",p))!=wstring::npos;p+=5)path.replace(p,1,L"  ›  ");
        if(marked.size()>1)path=ru(L"Выбрано: ")+to_wstring(marked.size());
        else if(chosen>=0&&chosen<int(entries.size()))path=leaf(t.path)+L"   ›   "+entries[chosen].name;
        c.text(path,{245,h-39,w-(rowsOnly?354.f:530.f),39},13,fg);
        if(!rowsOnly){c.sym(0xeb9f,{w-272,h-39,20,39},10,muted);c.sym(0xeb9f,{w-126,h-39,20,39},16,muted);slider(c,{w-244,h-22,112,5},FileSlider,(fs-48)/112);}
        c.text(to_wstring(view.size())+ru(L" шт."),{w-110,h-39,92,39},13,muted,400,2);
    }
    // A plain list of names beside the main one: the folder above or the folder below.
    void sideColumn(Canvas& c,Box b,const vector<FileItem>& items,const wstring& here,int id){
        c.rt->PushAxisAlignedClip(b.rect(),D2D1_ANTIALIAS_MODE_ALIASED);
        // The open folder stays in sight.
        int current=-1,fit=max(1,int(b.h/30));
        for(int i=0;i<int(items.size());i++)if(items[i].name==here)current=i;
        int first=clamp(current-fit/2,0,max(0,int(items.size())-fit));
        for(int n=0;n<min(fit+1,40)&&first+n<int(items.size());n++){
            auto& item=items[first+n];float y=b.y+6+n*30;bool on=first+n==current;
            if(on)c.box({b.x+5,y,b.w-10,28},7,accent,.85f);
            else if(item.directory)area(c,{b.x+5,y,b.w-10,min(28.f,b.y+b.h-y)},id+n);
            c.sym(item.directory?0xe8b7:0xe8a5,{b.x+9,y,26,28},14,on?white:item.directory?accent:muted);
            c.text(item.name,{b.x+38,y,b.w-56,28},13,on?white:fg,500);
            if(item.directory)c.sym(0xe76c,{b.x+b.w-24,y,16,28},8,on?white:muted);
        }
        sideFirst[id>=760]=first;
        c.rt->PopAxisAlignedClip();c.line(b.x+b.w,b.y,b.x+b.w,b.y+b.h,1,edge);
    }
    int sideFirst[2]{};
    // Right of the files: the folder below, or everything known about the chosen file.
    void sidePanel(Canvas& c,Box b){
        c.line(b.x,b.y,b.x,b.y+b.h,1,edge);
        if(chosen<0||chosen>=int(entries.size())){c.text(ru(L"Выберите файл"),{b.x,b.y+60,b.w,40},14,muted,450,1);return;}
        auto& item=entries[chosen];auto path=pathOf(chosen);
        if(prefs.on[FileColumns]&&item.directory){lookBelow();sideColumn(c,b,belowItems,L"",760);return;}
        details.read(path,item);
        Box pic{b.x+35,b.y+18,b.w-70,130};
        auto image=albums.thumbs.get(path,256);
        if(image&&image->w)drawPicture(c,*image,pic,false);else c.sym(item.directory?0xe8b7:0xe8a5,pic,54,muted,.6f);
        paragraph(c,item.name,{b.x+14,b.y+158,b.w-28,42},14,fg,650);
        float y=b.y+206;int mark=tags.of(path);
        auto line=[&](const wchar_t* name,const wstring& value){
            if(value.empty()||y+40>b.y+b.h)return;
            c.text(name,{b.x+14,y,b.w-28,18},11.5f,muted,500);c.text(value,{b.x+14,y+16,b.w-28,20},13,fg,500);y+=42;
        };
        line(ru(L"Вид"),details.kind);line(ru(L"Размер"),details.size);line(ru(L"Точек на картинке"),details.picture);
        line(ru(L"Создан"),details.made);line(ru(L"Изменён"),details.changed);line(ru(L"Метка"),mark<0?L"":tagNames[mark]);
    }
    // Over the list of files: sizes of folders, equal files or new names.
    void toolView(Canvas& c,float w,float h){
        const float x=216,len=w-232;
        auto& r=digger.rows;
        c.box({200,0,w-200,98},0,fg,.035);
        const wchar_t* titles[]={L"",ru(L"Что занимает место"),ru(L"Одинаковые файлы"),ru(L"Новые имена")};
        c.text(titles[tool],{x,8,len-240,36},20,fg,650);
        button(c,{w-126,14,110,34},900,tool==Rename&&!renaming.made.empty()?ru(L"Готово"):ru(L"Закрыть"));
        int count=0;
        if(tool==Rename){
            count=int(renaming.list.size());
            c.box({x,54,len-250,33},8,fg,.06f);if(focus==25)c.box({x,54,len-250,33},8,accent,.8f,2);
            area(c,{x,54,len-250,33},25);
            const Box line{x+12,54,len-274,33};auto& shown=renaming.pattern;
            if(shown.empty())c.text(ru(L"Отпуск ##"),line,14,muted);
            if(focus==25)c.typed(shown,line,14,fg,accent);else c.text(shown,line,14,fg);
            bool done=!renaming.made.empty();
            button(c,{w-256,54,240,33},done?902:renaming.pattern.empty()?0:901,done?ru(L"Вернуть старые имена"):ru(L"Переименовать: ")+to_wstring(count),!done&&!renaming.pattern.empty());
        }else{
            unsigned long long total=0,spare=0;int last=0;
            for(size_t i=0;i<r.size();i++){total+=r[i].bytes;if(r[i].group&&r[i].group==last)spare+=r[i].bytes;last=r[i].group;}
            wstring note=digger.busy?ru(L"Смотрю файлы: ")+to_wstring(digger.s->seen):tool==Room?FileItem{L"",false,total}.sizeText()+ru(L" всего"):
                r.empty()?ru(L"Одинаковых файлов нет"):ru(L"Лишние копии занимают ")+FileItem{L"",false,spare}.sizeText();
            c.text(leaf(toolPath)+L"   •   "+note,{x,50,len-300,40},14,muted,500);
            if(tool==Room&&parentOf(toolPath)!=toolPath)button(c,{w-126,54,110,33},905,ru(L"Выше"));
            if(tool==Twins&&!r.empty()){
                button(c,{w-346,54,150,33},903,ru(L"Отметить лишние"));
                button(c,{w-186,54,170,33},doomed.empty()?0:904,ru(L"В корзину: ")+to_wstring(doomed.size()),!doomed.empty());
            }
            count=int(r.size());
        }
        c.line(200,97,w,97,1,edge);
        const float dy=38;columns=1;rows=max(1,int((h-108)/dy));maxScroll=max(0,count-rows);scroll=clamp(scroll,0,maxScroll);
        if(scrollY.to!=scroll||!motion::options.panels)scrollY.snap(float(scroll));
        float pos=clamp(scrollY.value(paintTime),0.f,float(maxScroll));
        c.rt->PushAxisAlignedClip({201,98,w,h},D2D1_ANTIALIAS_MODE_ALIASED);
        for(int n=int(pos);n<count&&n<int(pos)+rows+2;n++){
            float y=104+(n-pos)*dy;Box b{x-6,max(98.f,y),len+4,min(dy-2,y+dy-2-98)};
            if(tool==Rename){
                bool done=!renaming.made.empty();
                c.text(fileName(renaming.list[n]),{x+4,y,len/2-30,36},13.5f,muted,500);c.sym(0xe72a,{x+len/2-22,y,30,36},12,muted);
                c.text(done?fileName(renaming.made[n]):renaming.target(n),{x+len/2+14,y,len/2-24,36},13.5f,fg,600);
            }else{
                auto& one=r[n];area(c,b,1000+n,tool==Room&&n==chosen);
                bool lit=tool==Room&&n==chosen;
                if(tool==Room){
                    float part=r[0].bytes?float(double(one.bytes)/r[0].bytes):0;
                    if(!lit)c.box({x-2,y+30,max(2.f,(len-4)*part),4},2,one.directory?accent:0xff9500,.75f);
                    c.sym(one.directory?0xe8b7:0xe8a5,{x,y-2,30,34},15,lit?white:one.directory?accent:muted);
                    c.text(fileName(one.path),{x+36,y-2,len-170,34},14,lit?white:fg,500);
                }else{
                    bool on=doomed.count(n);if(!n||r[n-1].group!=one.group)c.line(x,y-1,x+len,y-1,1,fg,.22f);
                    c.box({x+4,y+9,18,18},5,on?accent:fg,on?1:.14f);if(on)c.sym(0xe73e,{x+4,y+9,18,18},10,white);
                    c.text(fileName(one.path),{x+36,y,len*.42f,36},13.5f,fg,600);
                    c.text(parentOf(one.path),{x+44+len*.42f,y,len*.58f-150,36},12.5f,muted,450);
                }
                c.text(FileItem{L"",false,one.bytes}.sizeText(),{x+len-110,y-(tool==Room?2:0),100,tool==Room?34.f:36.f},13.5f,lit?white:muted,600,2);
            }
        }
        c.rt->PopAxisAlignedClip();
        if(tool==Rename&&renaming.pattern.empty())c.text(ru(L"#  номер      *  старое имя      IMG > Фото  замена части имени"),{x,h-36,len,28},13,muted,500);
        if(!count&&!digger.busy)c.text(tool==Twins?ru(L"Здесь нет повторов"):ru(L"Папка пуста"),{200,200,w-200,60},17,muted,450,1);
    }
    bool toolAction(int id,bool dbl){
        if(id==900){closeTool();refresh();return true;}
        if(id==905){openTool(Room,parentOf(toolPath));return true;}
        if(id==903){
            doomed.clear();
            for(int i=1;i<int(digger.rows.size());i++)if(digger.rows[i].group==digger.rows[i-1].group)doomed.insert(i);
            return true;
        }
        int n=id-1000;if(n<0||n>=int(digger.rows.size())||tool==Rename)return id>=1000;
        auto row=digger.rows[n];
        if(tool==Room){
            chosen=n;
            if(dbl){if(row.directory)openTool(Room,row.path);else ShellExecuteW(nullptr,L"open",L"explorer.exe",(L"/select,\""+row.path+L"\"").c_str(),nullptr,SW_SHOW);}
        }else if(!doomed.erase(n)){
            int kept=0;for(int i=0;i<int(digger.rows.size());i++)kept+=i!=n&&digger.rows[i].group==row.group&&!doomed.count(i);
            if(kept)doomed.insert(n); // one of them always stays
        }
        return true;
    }
    // Ids: 390-394 header and viewer, 399 all albums, 400+ sidebar, 1000+ tiles.
    void albumView(Canvas& c,float w,float h){
        auto& a=albums;
        c.text(ru(L"Фото"),{20,13,166,32},22,fg,700);
        auto entry=[&](float y,int i,wchar_t glyph,const wstring& title){
            bool on=a.album==i;
            area(c,{11,y,178,32},400+i,on);
            c.sym(glyph,{17,y,32,32},15,on?white:accent);
            c.text(title,{52,y,132,32},13.5f,on?white:fg,500);
        };
        entry(52,0,0xe8b9,ru(L"Медиатека"));entry(85,-1,0xe80a,ru(L"Все альбомы"));
        entry(118,1,0xe714,ru(L"Видео"));entry(151,2,0xe7f4,ru(L"Снимки экрана"));
        c.text(ru(L"Альбомы"),{20,192,166,26},13,muted,600);
        for(int i=3;i<int(a.list.size())&&219+33*(i-2)<h-103;i++)entry(219+33*(i-3),i,0xe8b7,a.list[i].title);
        button(c,{12,h-95,176,33},101,ru(L"Настройки"));
        button(c,{12,h-52,176,33},41,ru(L"В Проводнике"));
        auto tool=[&](float x,float y,int id,wchar_t glyph){
            area(c,{x,y,36,36},id);c.sym(glyph,{x,y,36,36},17,fg);
        };
        auto cur=a.current();
        if(cur&&a.photo>=0){
            auto& item=cur->items[a.photo];
            fg=white;muted=0xb4b7c4;
            c.box({200,0,w-200,h},0,0x101117);
            Box view{260,64,w-320,h-84};
            auto big=a.thumbs.get(item.path,1400);
            auto pic=big&&big->w?big:a.thumbs.get(item.path,256);
            if(pic&&pic->w)drawPicture(c,*pic,view,false);
            else c.sym(item.video?0xe714:0xeb9f,view,54,muted,.6f);
            if(item.video){
                float x=view.x+view.w/2,y=view.y+view.h/2;
                targets.push_back({{x-38,y-38,76,76},393});
                c.dot(x,y,38,0,.55f+.2f*warmth(393));c.sym(0xe768,{x-38,y-38,76,76},32,white);
            }
            tool(210,13,390,0xe72b);
            c.text(leaf(item.path),{254,8,w-640,30},15,white,600);
            c.text(to_wstring(a.photo+1)+ru(L" из ")+to_wstring(cur->items.size()),{254,32,220,20},12,muted);
            button(c,{w-348,14,104,34},393,ru(L"Открыть"));
            button(c,{w-234,14,216,34},394,ru(L"Показать в Проводнике"));
            if(a.photo>0)tool(212,h/2-18,391,0xe76b);
            if(a.photo+1<int(cur->items.size()))tool(w-48,h/2-18,392,0xe76c);
            return;
        }
        if(cur)tool(210,13,390,0xe72b);
        c.text(cur?cur->title:ru(L"Альбомы"),{cur?254.f:216.f,8,w-420,46},24,fg,700);
        vector<int> shown;
        if(!cur)for(int i=0;i<int(a.list.size());i++)if(!a.list[i].items.empty())shown.push_back(i);
        int count=cur?int(cur->items.size()):int(shown.size());
        if(cur)c.text(to_wstring(count)+ru(L" шт."),{w-170,8,152,46},14,muted,450,2);
        const float x0=216,len=w-236,top=62,gap=cur?4:18,ideal=cur?124:164;
        int cols=max(2,int((len+gap)/(ideal+gap)));
        float cell=(len-(cols-1)*gap)/cols,row=cell+(cur?gap:62);
        a.maxScroll=max(0.f,(count+cols-1)/cols*row+14-(h-top));
        a.scroll=clamp(a.scroll,0.f,a.maxScroll);
        if(scrollY.to!=a.scroll)scrollY.snap(a.scroll);
        float pos=clamp(scrollY.value(paintTime),0.f,a.maxScroll);
        c.rt->PushAxisAlignedClip({201,top,w,h},D2D1_ANTIALIAS_MODE_ALIASED);
        for(int n=int(pos/row)*cols;n<count;n++){
            Box b{x0+n%cols*(cell+gap),top+n/cols*row-pos,cell,cell};
            if(b.y>=h)break;
            int id=1000+(cur?n:shown[n]);
            const Photo& item=cur?cur->items[n]:a.list[shown[n]].items[0];
            Box zone=b;if(zone.y<top){zone.h-=top-zone.y;zone.y=top;}
            if(zone.h>0)targets.push_back({zone,id});
            float glow=warmth(id);
            auto image=a.thumbs.get(item.path,256);
            auto fill=[&]{
                c.box(b,0,fg,.08f);
                if(image&&image->w)drawPicture(c,*image,b,true);
                else c.sym(item.video?0xe714:0xeb9f,b,30,muted,image?.8f:.3f);
                if(glow>0)c.box(b,0,white,.13f*glow);
            };
            if(cur){
                fill();
                if(item.video){c.dot(b.x+b.w-17,b.y+b.h-17,11,0,.55f);c.sym(0xe768,{b.x+b.w-28,b.y+b.h-28,22,22},10,white);}
            }else{
                c.shadow(b,16,.16f+.12f*glow);
                c.clipped(b,16,fill);c.box(b,16,fg,.10f,1);
                c.text(a.list[shown[n]].title,{b.x+2,b.y+cell+6,cell-4,22},14,fg,600);
                c.text(to_wstring(a.list[shown[n]].items.size()),{b.x+2,b.y+cell+27,cell-4,19},12.5f,muted);
            }
        }
        c.rt->PopAxisAlignedClip();
        if(a.maxScroll>0){
            float track=h-top-16,thumb=max(30.f,track*(h-top)/(a.maxScroll+h-top));
            c.box({w-9,top+8+(track-thumb)*pos/a.maxScroll,4,thumb},2,muted,.6f);
        }
        if(!count){
            c.sym(0xeb9f,{200,h/2-80,w-200,60},44,muted,.7f);
            c.text(a.loading?ru(L"Собираю фото…"):ru(L"Здесь пока нет фото и видео"),{200,h/2-14,w-200,40},17,muted,500,1);
        }
    }
    void scrollAlbum(float to){
        albums.scroll=clamp(to,0.f,albums.maxScroll);
        scrollY.aim(motion::now(),albums.scroll,motion::options.panels?170:0);
    }
    void albumAction(int id){
        auto& a=albums;auto cur=a.current();
        wstring path=cur&&a.photo>=0?cur->items[a.photo].path:L"";
        if(id==390){bool grid=a.photo<0;a.back();if(grid)scrollY.snap(0);}
        else if(id==391||id==392)a.step(id==391?-1:1);
        else if(id==393&&!path.empty())openPath(path);
        else if(id==394&&!path.empty())
            ShellExecuteW(nullptr,L"open",L"explorer.exe",(L"/select,\""+path+L"\"").c_str(),nullptr,SW_SHOW);
        else if(id==41)openFolder(path.empty()&&cur&&!cur->items.empty()?fs::path(cur->items[0].path).parent_path().wstring():
            path.empty()?folders[4]:fs::path(path).parent_path().wstring());
        else if(id>=399&&id<1000){a.open(id-400);scrollY.snap(0);}
        else if(id>=1000){
            if(!cur){a.open(id-1000);scrollY.snap(0);}
            else if(id-1000<int(cur->items.size()))a.photo=id-1000;
        }
        hot=-1;targets.clear();
    }
    bool albumKey(WPARAM key){
        auto& a=albums;
        if(key==VK_ESCAPE||key==VK_BACK){
            if(a.photo<0&&a.album<0)return false;
            albumAction(390);return true;
        }
        if(a.photo>=0){
            if(key==VK_LEFT||key==VK_RIGHT)albumAction(key==VK_LEFT?391:392);
            else if(key==VK_RETURN)albumAction(393);
            return true;
        }
        if(key==VK_HOME||key==VK_END)scrollAlbum(key==VK_HOME?0:a.maxScroll);
        else if(key==VK_PRIOR||key==VK_NEXT)scrollAlbum(a.scroll+(key==VK_PRIOR?-420:420));
        else if(key==VK_UP||key==VK_DOWN)scrollAlbum(a.scroll+(key==VK_UP?-120:120));
        return true;
    }
    void folderAction(int id,bool dbl){
        auto& t=tabs[tab];
        if(tool&&toolAction(id,dbl))return;
        if(tool&&(id==42||id==43||id==44||id==45||id==46||id>=300))closeTool();
        if(id>=1000&&id-1000<int(entries.size())){
            int before=chosen;bool ctrl=GetKeyState(VK_CONTROL)<0&&!dbl,shift=GetKeyState(VK_SHIFT)<0&&!dbl;
            chosen=id-1000;
            if(ctrl){
                if(marked.empty()&&before>=0)marked.insert(before);
                if(!marked.erase(chosen))marked.insert(chosen);
                else chosen=marked.empty()?-1:*marked.begin();
            }else if(shift&&before>=0){
                marked.clear();for(int i:view)if(i>=min(before,chosen)&&i<=max(before,chosen))marked.insert(i);
            }else marked.clear();
            if(dbl){
                auto full=pathOf(chosen);
                if(entries[chosen].directory||archiveOf(full)==full)navigate(full);
                else if(!archiveOf(full).empty()){if(unpack)unpack(full);}
                else openPath(full);
            }
        }
        else if(id>=700&&id<760){int n=sideFirst[0]+id-700;if(n<int(aboveItems.size()))navigate(joined(parentOf(t.path),aboveItems[n].name));}
        else if(id>=760&&id<820){int n=sideFirst[1]+id-760;if(n<int(belowItems.size()))navigate(joined(belowPath,belowItems[n].name));}
        else if(id>=910&&id<910+int(size(tagColors))){tagOnly=tagOnly==id-910?-1:id-910;rebuild=true;resetScroll();chosen=-1;marked.clear();}
        else if(id>=300&&id<307)navigate(folders[id-300]);
        else if(id>=330&&id<330+int(tabs.size())){tab=id-330;filter.clear();refresh();}
        else if(id>=350&&id<350+int(tabs.size())&&tabs.size()>1){
            int index=id-350;tabs.erase(tabs.begin()+index);
            tab=clamp(tab-int(tab>index),0,int(tabs.size())-1);filter.clear();refresh();
        }else if(id==41)openFolder(t.path);
        else if(id==42||id==43){
            auto& history=id==42?t.back:t.next;
            if(!history.empty()){(id==42?t.next:t.back).push_back(t.path);t.path=history.back();history.pop_back();filter.clear();refresh();}
        }else if(id==44)navigate(fs::path(t.path).parent_path().wstring());
        else if(id==45){list=!list;resetScroll();revealChosen=chosen>=0;targets.clear();}
        else if(id==46)refresh();
        else if(id==47&&tabs.size()<6){tabs.emplace_back(folders[0]);tab=tabs.size()-1;filter.clear();refresh();}
        else if(id==-1){chosen=-1;marked.clear();}
    }
};
static Space spaceUI;
