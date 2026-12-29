#pragma once
#include "thumbs.h"
// The photo library: every picture and video below «Изображения» and «Видео»,
// grouped like the phone does. Files are only read, never moved or changed.
struct Photo {
    wstring path;
    uint64_t time=0;
    bool video=false;
};
struct Album {
    wstring title;
    vector<Photo> items;
};
struct Albums {
    static constexpr size_t limit=20000;
    vector<Album> list;   // 0 library, 1 videos, 2 screenshots, then one per folder
    int album=-1,photo=-1; // -1: the page with all albums, -1: the grid
    float scroll=0,maxScroll=0;
    int columns=1;
    bool loading=false;
    Thumbs thumbs;
    struct Shared {mutex guard;vector<Album> result;bool done=false;};
    shared_ptr<Shared> shared;

    // 0: neither, 1: picture, 2: video
    static int kind(const wstring& name){
        auto dot=name.rfind(L'.');
        if(dot==wstring::npos)return 0;
        wstring ext=name.substr(dot+1);
        for(auto e:{L"jpg",L"jpeg",L"png",L"gif",L"bmp",L"webp",L"heic",L"tif",L"tiff",L"jxr",L"avif",L"jfif"})
            if(!_wcsicmp(ext.c_str(),e))return 1;
        for(auto e:{L"mp4",L"mov",L"mkv",L"avi",L"webm",L"wmv",L"m4v"})if(!_wcsicmp(ext.c_str(),e))return 2;
        return 0;
    }
    static wstring title(const wstring& folder){
        static const pair<const wchar_t*,const wchar_t*> names[]={{L"Screenshots",ru(L"Снимки экрана")},
            {L"Camera Roll",ru(L"Камера")},{L"Saved Pictures",ru(L"Сохранённые")},{L"Captures",ru(L"Записи экрана")}};
        for(auto [from,to]:names)if(!_wcsicmp(folder.c_str(),from))return to;
        return folder;
    }
    static void walk(const wstring& folder,vector<Photo>& out,size_t& total,int depth=0){
        WIN32_FIND_DATAW f{};
        HANDLE h=FindFirstFileExW((folder+L"\\*").c_str(),FindExInfoBasic,&f,FindExSearchNameMatch,nullptr,0);
        if(h==INVALID_HANDLE_VALUE)return;
        do{
            if(f.dwFileAttributes&(FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_REPARSE_POINT))continue;
            wstring name=f.cFileName;
            if(name==L"."||name==L"..")continue;
            if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){if(depth<8)walk(folder+L"\\"+name,out,total,depth+1);}
            else if(int type=kind(name)){
                out.push_back({folder+L"\\"+name,(uint64_t(f.ftLastWriteTime.dwHighDateTime)<<32)|f.ftLastWriteTime.dwLowDateTime,type==2});
                total++;
            }
        }while(total<limit&&FindNextFileW(h,&f));
        FindClose(h);
    }
    static vector<Album> scan(const vector<wstring>& roots){
        vector<Album> all{{ru(L"Медиатека"),{}},{ru(L"Видео"),{}},{ru(L"Снимки экрана"),{}}};
        size_t total=0;
        for(auto& root:roots){
            WIN32_FIND_DATAW f{};
            HANDLE h=root.empty()?INVALID_HANDLE_VALUE:FindFirstFileW((root+L"\\*").c_str(),&f);
            if(h==INVALID_HANDLE_VALUE)continue;
            do{
                if(f.dwFileAttributes&(FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_REPARSE_POINT))continue;
                wstring name=f.cFileName;
                if(name==L"."||name==L"..")continue;
                vector<Photo> found;
                if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
                    walk(root+L"\\"+name,found,total);
                    if(found.empty())continue;
                    wstring label=title(name);
                    size_t i=2;
                    while(i<all.size()&&_wcsicmp(all[i].title.c_str(),label.c_str()))i++;
                    if(i==all.size())all.push_back({label,{}});
                    all[i].items.insert(all[i].items.end(),found.begin(),found.end());
                }else if(int type=kind(name)){
                    found.push_back({root+L"\\"+name,(uint64_t(f.ftLastWriteTime.dwHighDateTime)<<32)|f.ftLastWriteTime.dwLowDateTime,type==2});
                    total++;
                }
                for(auto& p:found){all[0].items.push_back(p);if(p.video)all[1].items.push_back(p);}
            }while(total<limit&&FindNextFileW(h,&f));
            FindClose(h);
        }
        for(auto& a:all)sort(a.items.begin(),a.items.end(),[](auto& x,auto& y){return x.time>y.time;});
        sort(all.begin()+3,all.end(),[](auto& x,auto& y){return StrCmpLogicalW(x.title.c_str(),y.title.c_str())<0;});
        return all;
    }
    void start(const vector<wstring>& roots,HWND notify,UINT message){
        if(loading)return;
        loading=true;shared=make_shared<Shared>();
        try{
            thread([s=shared,roots,notify,message]{
                auto result=scan(roots);
                {lock_guard lock(s->guard);s->result=move(result);s->done=true;}
                PostMessageW(notify,message,0,0);
            }).detach();
        }catch(const system_error&){loading=false;}
    }
    void receive(){
        if(!loading||!shared)return;
        lock_guard lock(shared->guard);
        if(!shared->done)return;
        wstring open=current()?current()->title:L"";
        wstring shown=current()&&photo>=0?current()->items[photo].path:L"";
        list=move(shared->result);loading=false;
        album=photo=-1;
        for(int i=0;i<int(list.size())&&!open.empty();i++)if(list[i].title==open)album=i;
        if(auto a=current();a&&!shown.empty())for(int i=0;i<int(a->items.size());i++)if(a->items[i].path==shown)photo=i;
    }
    Album* current(){return album>=0&&album<int(list.size())?&list[album]:nullptr;}
    void open(int i){album=i<int(list.size())?i:-1;photo=-1;scroll=0;}
    void step(int by){if(auto a=current();a&&photo>=0)photo=clamp(photo+by,0,int(a->items.size())-1);}
    bool back(){
        if(photo>=0)photo=-1;
        else if(album>=0)open(-1);
        else return false;
        return true;
    }
    void close(){thumbs.clear();list.clear();open(-1);loading=false;shared.reset();}
};
