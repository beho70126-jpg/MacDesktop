#pragma once
#include "thumbs.h"
#include "winkey.h"
// How often a program of the list was opened, for the three shown at once.
struct Usage {
    map<wstring,int> count;
    static wstring path(){return root+L"\\usage.txt";}
    void load(){
        count.clear();auto f=_wfopen(path().c_str(),L"rt, ccs=UTF-8");if(!f)return;
        wchar_t buf[1200];
        while(fgetws(buf,1200,f)&&count.size()<500){
            buf[wcscspn(buf,L"\r\n")]=0;auto tab=wcschr(buf,L'\t');if(tab&&tab[1])count[tab+1]=clamp(_wtoi(buf),0,1000);
        }
        fclose(f);
    }
    void add(const wstring& id){
        if(++count[id]>200)for(auto& [k,n]:count)n/=2; // old habits fade
        if(auto f=_wfopen(path().c_str(),L"wt, ccs=UTF-8")){for(auto& [k,n]:count)if(n)fwprintf(f,L"%d\t%ls\n",n,k.c_str());fclose(f);}
    }
    vector<wstring> top(size_t most)const{
        vector<pair<int,wstring>> all;for(auto& [k,n]:count)if(n>1)all.push_back({-n,k});
        sort(all.begin(),all.end());vector<wstring> out;
        for(size_t i=0;i<min(most,all.size());i++)out.push_back(all[i].second);
        return out;
    }
};
static Usage usage;
// MacDesktop's own menu for the Win key: search and all installed programs.
struct Launcher {
    static constexpr float width=900,height=672;
    static constexpr int columns=7,rows=4;
    static constexpr float cellW=118,cellH=108,top=98;
    enum {Lock=2,Sleep,Restart,Shutdown,NativeStart,Options,Folder,Back,Often=500};
    struct App {wstring name,id;};
    // The user's own folders of programs. In the view a folder is Folders + its number.
    struct Group {wstring name;vector<wstring> ids;};
    static constexpr int Folders=100000;
    vector<Group> groups;
    int inside=-1;
    vector<int> often;
    static wstring groupPath(){return root+L"\\app-folders.txt";}
    void loadGroups(){
        groups.clear();auto f=_wfopen(groupPath().c_str(),L"rt, ccs=UTF-8");if(!f)return;
        wchar_t buf[8192];
        while(fgetws(buf,8192,f)&&groups.size()<40){
            buf[wcscspn(buf,L"\r\n")]=0;Group g;wchar_t* rest=nullptr;
            for(auto part=wcstok(buf,L"\t",&rest);part;part=wcstok(nullptr,L"\t",&rest))if(g.name.empty())g.name=part;else g.ids.push_back(part);
            if(!g.ids.empty())groups.push_back(move(g));
        }
        fclose(f);
    }
    void saveGroups(){
        erase_if(groups,[](auto& g){return g.ids.empty();});
        if(auto f=_wfopen(groupPath().c_str(),L"wt, ccs=UTF-8")){
            for(auto& g:groups){fputws(g.name.c_str(),f);for(auto& id:g.ids)fwprintf(f,L"\t%ls",id.c_str());fputws(L"\n",f);}
            fclose(f);screen::tell(screen::Marks);
        }
    }
    int groupOf(const wstring& id)const{
        for(int i=0;i<int(groups.size());i++)if(find(groups[i].ids.begin(),groups[i].ids.end(),id)!=groups[i].ids.end())return i;
        return -1;
    }
    // Moves a program into a folder. The number after the last one makes a new folder, -1 takes it out.
    void put(const wstring& id,int group,const wstring& name=L""){
        for(auto& g:groups)erase(g.ids,id);
        if(group==int(groups.size()))groups.push_back({name,{}});
        if(group>=0&&group<int(groups.size())&&groups[group].ids.size()<60)groups[group].ids.push_back(id);
        inside=-1;saveGroups();match();
    }
    const App* appOf(const wstring& id)const{for(auto& a:apps)if(a.id==id)return &a;return nullptr;}
    struct Shared {mutex guard;vector<App> result;bool done=false,running=false;};
    vector<App> apps;
    vector<int> view;
    vector<pair<Box,int>> buttons;
    wstring query;
    int selected=-1,hot=-1,scroll=0,wheelRest=0;
    motion::Tween glide;
    Thumbs icons;
    shared_ptr<Shared> shared=make_shared<Shared>();

    static bool noise(const wstring& name){
        for(auto word:{L"uninstall",L"видалити ",L"видалення ",L"деінстал",L"deinstall",L"entfernen",L"odinštal",L"odstrániť ",L"卸载",L"удалить ",L"удаление ",L"деинстал"})if(StrStrIW(name.c_str(),word))return true;
        return false;
    }
    static vector<App> installed(){
        vector<App> out;
        IShellItem* folder=nullptr;IEnumShellItems* list=nullptr;
        if(SUCCEEDED(SHGetKnownFolderItem(FOLDERID_AppsFolder,KF_FLAG_DEFAULT,nullptr,IID_PPV_ARGS(&folder)))&&
           SUCCEEDED(folder->BindToHandler(nullptr,BHID_EnumItems,IID_PPV_ARGS(&list)))){
            IShellItem* item=nullptr;
            while(list->Next(1,&item,nullptr)==S_OK){
                PWSTR name=nullptr,id=nullptr;
                if(SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY,&name))&&
                   SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING,&id))&&!noise(name))out.push_back({name,id});
                CoTaskMemFree(name);CoTaskMemFree(id);drop(item);
            }
        }
        drop(list);drop(folder);
        sort(out.begin(),out.end(),[](auto& a,auto& b){return StrCmpLogicalW(a.name.c_str(),b.name.c_str())<0;});
        return out;
    }
    double refreshed=0;
    // The list is long to read, and Windows keeps a little memory after each reading: once a minute is enough.
    void refresh(HWND notify,UINT message){
        if(!apps.empty()&&motion::now()-refreshed<60000)return;
        refreshed=motion::now();
        {lock_guard lock(shared->guard);if(shared->running)return;shared->running=true;}
        try{
            thread([s=shared,notify,message]{
                CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
                auto result=installed();
                CoUninitialize();
                {lock_guard lock(s->guard);s->result=move(result);s->done=true;s->running=false;}
                PostMessageW(notify,message,0,0);
            }).detach();
        }catch(const system_error&){shared->running=false;}
    }
    void receive(){
        {lock_guard lock(shared->guard);if(!shared->done)return;shared->done=false;apps=move(shared->result);}
        int keep=selected;match();if(keep<int(view.size()))selected=keep;
    }
    void match(){
        view.clear();often.clear();
        if(!query.empty())inside=-1;
        else{
            for(auto& id:usage.top(3))if(auto a=appOf(id))often.push_back(int(a-apps.data()));
            if(inside<0)for(int g=0;g<int(groups.size());g++)view.push_back(Folders+g);
        }
        // Names that begin with the query come first.
        for(bool start:{true,false})for(int i=0;i<int(apps.size());i++){
            bool begins=!query.empty()&&StrCmpNIW(apps[i].name.c_str(),query.c_str(),int(query.size()))==0;
            if(query.empty()&&groupOf(apps[i].id)!=inside)continue;
            if(query.empty()?!start:start?begins:!begins&&StrStrIW(apps[i].name.c_str(),query.c_str()))view.push_back(i);
        }
        selected=query.empty()||view.empty()?-1:0;scroll=0;glide.snap(0);
    }
    void reset(){query.clear();inside=-1;hot=-1;wheelRest=0;match();}
    int last()const{return max(0,(int(view.size())+columns-1)/columns-rows);}
    void scrollTo(int row,double t){
        scroll=clamp(row,0,last());glide.aim(t,float(scroll),motion::options.desktop?170:0);
    }
    void wheel(int delta,double t){
        wheelRest+=delta;int steps=wheelRest/WHEEL_DELTA;wheelRest%=WHEEL_DELTA;
        if(steps)scrollTo(scroll-steps,t);
    }
    bool key(WPARAM k,double t){
        int by=k==VK_LEFT?-1:k==VK_RIGHT?1:k==VK_UP?-columns:k==VK_DOWN?columns:k==VK_PRIOR?-columns*rows:k==VK_NEXT?columns*rows:0;
        if(!by||view.empty())return false;
        selected=selected<0?scroll*columns:clamp(selected+by,0,int(view.size())-1);
        int row=selected/columns;
        if(row<scroll)scrollTo(row,t);else if(row>=scroll+rows)scrollTo(row-rows+1,t);
        return true;
    }
    int hit(float x,float y)const{
        for(auto& [b,id]:buttons)if(b.has(x,y))return id;
        return -1;
    }
    void draw(Canvas& c,double t,const wstring& user){
        bool dark=prefs.dark;
        const Color fg=dark?white:ink,muted=dark?0xc1c6d4:0x555868,accent=accentColor();
        buttons.clear();
        Box outer{14,12,width-28,height-28};
        c.shadow(outer,30,.45f,1.1f);
        frosted(c,outer,30);
        Box search{width/2-210,30,420,44};
        c.box(search,22,dark?white:0xffffff,dark?.10f:.5f);c.box(search,22,fg,.12f,1);
        c.sym(0xe721,{search.x+12,30,34,44},17,muted);
        c.text(query.empty()?ru(L"Поиск программ"):query+L"│",{search.x+50,30,350,44},17,query.empty()?muted:fg,450);
        float pos=glide.value(t),left=(width-columns*cellW)/2,bottom=top+rows*cellH;
        c.rt->PushAxisAlignedClip({14,top-4,width-14,bottom},D2D1_ANTIALIAS_MODE_ALIASED);
        for(int n=max(0,int(pos))*columns;n<int(view.size());n++){
            float x=left+n%columns*cellW,y=top+(n/columns-pos)*cellH;
            if(y>=bottom)break;
            int group=view[n]>=Folders?view[n]-Folders:-1;
            Box cell{x+3,y,cellW-6,cellH-6};
            Box area=cell;if(area.y<top){area.h-=top-area.y;area.y=top;}
            area.h=min(area.h,bottom-area.y);
            if(area.h>0)buttons.push_back({area,1000+n});
            if(n==selected)c.box(cell,16,accent,.85f);else if(hot==1000+n)c.box(cell,16,fg,.10f);
            Box pic{x+(cellW-54)/2,y+10,54,54};
            if(group>=0){
                auto& g=groups[group];
                c.grad(pic,13,dark?white:0xc9d3ea,dark?white:0xaebbdc,dark?.20f:.9f,dark?.12f:.9f);c.box(pic,13,dark?white:fg,.12f,1);
                for(int k=0;k<min(4,int(g.ids.size()));k++){
                    auto small=icons.get(L"shell:AppsFolder\\"+g.ids[k],96);
                    Box at{pic.x+7+k%2*21.f,pic.y+7+k/2*21.f,19,19};
                    if(small&&small->w)drawPicture(c,*small,at,false);else c.box(at,5,accent,.7f);
                }
                c.text(g.name,{x+7,y+69,cellW-14,24},12.5f,n==selected?white:fg,600,1);continue;
            }
            auto& app=apps[view[n]];
            auto image=icons.get(L"shell:AppsFolder\\"+app.id,96);
            if(image&&image->w){
                // Icons without a background of their own get the same rounded tile as the rest.
                c.grad(pic,13,white,white,dark?.17f:.85f,dark?.07f:.55f);c.box(pic,13,dark?white:fg,.10f,1);
                c.clipped(pic,13,[&]{drawPicture(c,*image,pic,false);});
            }
            else{
                c.grad(pic,14,0x7f8cff,0x4a55c8,1,1,true);
                c.text(app.name.substr(0,1),pic,24,white,650,1);
            }
            c.text(app.name,{x+7,y+69,cellW-14,24},12.5f,n==selected?white:fg,500,1);
        }
        c.rt->PopAxisAlignedClip();
        if(view.empty()){
            c.sym(0xe721,{width/2-60,230,120,60},38,muted);
            c.text(apps.empty()?ru(L"Читаю список программ…"):ru(L"Ничего не найдено"),{100,292,width-200,36},17,fg,600,1);
        }
        if(last()){
            float track=rows*cellH-20,thumb=max(36.f,track*rows/(last()+rows));
            c.box({width-32,top+6+(track-thumb)*pos/last(),4,thumb},2,fg,.28f);
        }
        for(int k=0;k<int(often.size());k++){
            auto& app=apps[often[k]];Box b{search.x+search.w+26+k*56.f,30,46,46};
            buttons.push_back({b,Often+k});c.box(b,13,dark?white:0xffffff,hot==Often+k?.26f:dark?.10f:.7f);
            auto image=icons.get(L"shell:AppsFolder\\"+app.id,96);
            if(image&&image->w)drawPicture(c,*image,{b.x+6,b.y+6,34,34},false);else c.text(app.name.substr(0,1),b,18,fg,650,1);
        }
        if(inside>=0){
            Box b{40,32,180,40};buttons.push_back({b,Back});c.box(b,13,dark?white:0xffffff,hot==Back?.24f:dark?.10f:.7f);
            c.sym(0xe72b,{44,32,34,40},14,fg);c.text(groups[inside].name,{80,32,134,40},14.5f,fg,600);
        }
        float y=height-84;
        c.line(40,y-8,width-40,y-8,1,fg,.12f);
        c.dot(58,y+24,18,accent);c.text(user.empty()?L"•":user.substr(0,1),{40,y+6,36,36},17,white,650,1);
        bool sky=!meteo::city.empty()&&meteo::current.code>=0;
        c.text(user,{88,y+(sky?2:4),200,sky?24.f:40.f},15,fg,600);
        if(sky)c.text(to_wstring(meteo::current.degree)+L"°, "+meteo::words(meteo::current.code),{88,y+24,200,20},12.5f,muted,500);
        auto tool=[&](float x,int id,wchar_t glyph,const wchar_t* name,float w){
            Box b{x,y+4,w,40};buttons.push_back({b,id});
            c.box(b,13,dark?white:0xffffff,hot==id?.24f:dark?.09f:.65f);c.box(b,13,fg,.08f,1);
            c.sym(glyph,{x+(name?6:0),y+4,name?32:w,40},16,fg);
            if(name)c.text(name,{x+38,y+4,w-44,40},13.5f,fg,550);
        };
        tool(300,Folder,0xe8b7,ru(L"Файлы"),96);
        tool(404,Options,0xe713,ru(L"Параметры"),122);
        tool(534,NativeStart,0xe8a9,ru(L"Пуск Windows"),140);
        tool(width-212,Lock,0xe72e,nullptr,40);
        tool(width-166,Sleep,0xe708,nullptr,40);
        tool(width-120,Restart,0xe777,nullptr,40);
        tool(width-74,Shutdown,0xe7e8,nullptr,40);
    }
};
static Launcher launcher;
// The buttons under the clock screen. They live in a small window of their own,
// so pointing at one does not redraw the whole screen.
struct PowerRow {
    static constexpr float width=480,height=112,cell=120;
    int hot=-1;
    static int hit(float x,float y){
        return x<0||x>=width||y<0||y>=height?-1:Launcher::Lock+int(x/cell);
    }
    void draw(Canvas& c)const{
        const pair<wchar_t,const wchar_t*> items[]={{0xe72e,ru(L"Блокировка")},{0xe708,ru(L"Сон")},{0xe777,ru(L"Перезагрузка")},{0xe7e8,ru(L"Выключение")}};
        for(int i=0;i<4;i++){
            float x=cell*(i+.5f);bool on=hot==Launcher::Lock+i;
            // Nearly invisible, but it makes the whole cell clickable.
            c.box({i*cell,0,cell,height},0,white,.0045f);
            c.dot(x,36,31,0,.10f);c.dot(x,35,30,on?white:0x1b1d2a,on?.95f:.46f);c.dot(x,35,29.5f,white,on?1:.42f,1);
            c.sym(items[i].first,{x-30,5,60,60},22,on?0x181925:white);
            c.text(items[i].second,{i*cell,72,cell,26},13,white,600,1,on?1:.9f);
        }
    }
};
static PowerRow powerRow;
// Windows tells documented listeners when Start opens or closes. No keyboard hook is needed.
struct StartWatch final : IAppVisibilityEvents {
    HWND target=nullptr;
    IAppVisibility* source=nullptr;
    DWORD cookie=0;
    // One static object lives as long as the process, so the count is not used.
    ULONG STDMETHODCALLTYPE AddRef()override{return 2;}
    ULONG STDMETHODCALLTYPE Release()override{return 1;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        if(!out)return E_POINTER;
        *out=id==IID_IUnknown||id==__uuidof(IAppVisibilityEvents)?this:nullptr;
        return *out?S_OK:E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE AppVisibilityOnMonitorChanged(HMONITOR,MONITOR_APP_VISIBILITY,MONITOR_APP_VISIBILITY)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE LauncherVisibilityChange(BOOL visible)override{
        if(target)PostMessageW(target,WM_APP+34,visible,0);
        return S_OK;
    }
    void attach(HWND w){
        target=w;
        if(SUCCEEDED(CoCreateInstance(__uuidof(AppVisibility),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&source))))
            source->Advise(this,&cookie);
    }
    void detach(){
        target=nullptr;
        if(source&&cookie)source->Unadvise(cookie);
        drop(source);cookie=0;
    }
};
static StartWatch startWatch;
