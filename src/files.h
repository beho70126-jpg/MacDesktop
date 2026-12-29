#pragma once
#include <exdisp.h>
#include <shlguid.h>
#include <bcrypt.h>
#include <set>
#include <functional>
#include "listing.h"
// Everything the file window does with files. Copying, moving and deleting go through Windows itself,
// so its own questions, progress and "undo" work as in Explorer.
static wstring joined(const wstring& folder,const wstring& name){return folder.empty()||folder.back()==L'\\'?folder+name:folder+L"\\"+name;}
static wstring parentOf(const wstring& path){return fs::path(path).parent_path().wstring();}
// Where a path goes through an archive: the archive itself, or nothing.
static wstring archiveOf(const wstring& path){
    static const wchar_t* kinds[]={L".zip",L".7z",L".rar",L".tar",L".gz",L".tgz"};
    for(size_t at=path.find(L'\\');;at=path.find(L'\\',at+1)){
        wstring part=path.substr(0,at);
        if(any_of(begin(kinds),end(kinds),[&](auto k){return hasEnding(part,k);})){
            DWORD a=GetFileAttributesW(part.c_str());
            if(a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY))return part;
        }
        if(at==wstring::npos)return L"";
    }
}
static bool readArchive(const wstring& path,vector<FileItem>& out){
    IShellItem* item=nullptr;IEnumShellItems* list=nullptr;bool ok=false;
    if(SUCCEEDED(SHCreateItemFromParsingName(path.c_str(),nullptr,IID_PPV_ARGS(&item)))&&
       SUCCEEDED(item->BindToHandler(nullptr,BHID_EnumItems,IID_PPV_ARGS(&list)))){
        ok=true;IShellItem* one=nullptr;
        while(out.size()<20000&&list->Next(1,&one,nullptr)==S_OK){
            PWSTR name=nullptr;SFGAOF kind=0;ULONGLONG size=0;IShellItem2* more=nullptr;
            static const PROPERTYKEY sizeKey={{0xb725f130,0x47ef,0x101a,{0xa5,0xf1,0x02,0x60,0x8c,0x9e,0xeb,0xac}},12};
            one->GetAttributes(SFGAO_FOLDER,&kind);
            if(SUCCEEDED(one->QueryInterface(IID_PPV_ARGS(&more))))more->GetUInt64(sizeKey,&size);
            if(SUCCEEDED(one->GetDisplayName(SIGDN_PARENTRELATIVEPARSING,&name)))out.push_back({fileName(name),bool(kind&SFGAO_FOLDER),size});
            CoTaskMemFree(name);drop(more);drop(one);
        }
    }
    drop(list);drop(item);return ok;
}
struct FileJob {
    enum Kind {Copy,Move,Trash} kind=Copy;
    vector<wstring> from;wstring to;
    bool run()const{
        IFileOperation* op=nullptr;IShellItem* target=nullptr;BOOL stopped=FALSE;
        bool ok=SUCCEEDED(CoCreateInstance(CLSID_FileOperation,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&op)));
        bool same=kind==Copy&&!from.empty()&&sameName(parentOf(from[0]),to);
        if(ok)op->SetOperationFlags(kind==Trash?DWORD(FOF_ALLOWUNDO|FOF_NOCONFIRMATION|FOF_WANTNUKEWARNING|FOFX_RECYCLEONDELETE):
            DWORD(FOF_ALLOWUNDO|FOF_NOCONFIRMMKDIR|(same?FOF_RENAMEONCOLLISION:0)));
        if(ok&&kind!=Trash)ok=SUCCEEDED(SHCreateItemFromParsingName(to.c_str(),nullptr,IID_PPV_ARGS(&target)));
        for(auto& path:from){
            IShellItem* item=nullptr;
            if(!ok||FAILED(SHCreateItemFromParsingName(path.c_str(),nullptr,IID_PPV_ARGS(&item)))){ok=false;break;}
            ok=SUCCEEDED(kind==Copy?op->CopyItem(item,target,nullptr,nullptr):kind==Move?op->MoveItem(item,target,nullptr,nullptr):op->DeleteItem(item,nullptr));
            drop(item);
        }
        ok=ok&&SUCCEEDED(op->PerformOperations())&&SUCCEEDED(op->GetAnyOperationsAborted(&stopped))&&!stopped;
        drop(target);drop(op);return ok;
    }
    // On a thread of its own: a long copy must not stop the dock.
    void start(HWND notify,UINT message)const{
        if(from.empty())return;
        try{thread([job=*this,notify,message]{
            CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);bool ok=job.run();CoUninitialize();
            PostMessageW(notify,message,ok,0);
        }).detach();}catch(const system_error&){}
    }
};
// The same clipboard format that Explorer uses, in both directions.
static bool copyToClipboard(HWND w,const vector<wstring>& paths,bool move){
    if(paths.empty()||!OpenClipboard(w))return false;
    size_t chars=1;for(auto& p:paths)chars+=p.size()+1;
    HGLOBAL h=GlobalAlloc(GHND,sizeof(DROPFILES)+chars*sizeof(wchar_t)),e=GlobalAlloc(GHND,sizeof(DWORD));
    if(!h||!e){GlobalFree(h);GlobalFree(e);CloseClipboard();return false;}
    auto d=static_cast<DROPFILES*>(GlobalLock(h));d->pFiles=sizeof(DROPFILES);d->fWide=TRUE;
    auto out=reinterpret_cast<wchar_t*>(d+1);for(auto& p:paths){memcpy(out,p.c_str(),(p.size()+1)*sizeof(wchar_t));out+=p.size()+1;}
    GlobalUnlock(h);
    *static_cast<DWORD*>(GlobalLock(e))=move?DROPEFFECT_MOVE:DROPEFFECT_COPY;GlobalUnlock(e);
    EmptyClipboard();
    if(!SetClipboardData(CF_HDROP,h))GlobalFree(h);
    if(!SetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect"),e))GlobalFree(e);
    CloseClipboard();return true;
}
static FileJob pasteJob(HWND w,const wstring& to){
    FileJob job;job.to=to;
    if(!OpenClipboard(w))return job;
    if(auto h=GetClipboardData(CF_HDROP)){
        auto d=HDROP(h);UINT n=DragQueryFileW(d,~0u,nullptr,0);
        for(UINT i=0;i<n;i++){wstring path(DragQueryFileW(d,i,nullptr,0),0);DragQueryFileW(d,i,path.data(),UINT(path.size())+1);job.from.push_back(path);}
    }
    if(auto h=GetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect")))if(auto p=static_cast<DWORD*>(GlobalLock(h))){
        if(*p&DROPEFFECT_MOVE)job.kind=FileJob::Move;
        GlobalUnlock(h);
    }
    CloseClipboard();return job;
}
// Coloured marks. They belong to this program: Windows has none.
constexpr Color tagColors[]={0xff5b52,0xff9f0a,0xffd60a,0x34c759,0x0a84ff,0xbf5af2};
static const wchar_t* const tagNames[]={ru(L"Красная"),ru(L"Оранжевая"),ru(L"Жёлтая"),ru(L"Зелёная"),ru(L"Синяя"),ru(L"Фиолетовая")};
struct Tags {
    struct Less {bool operator()(const wstring& a,const wstring& b)const{return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_LESS_THAN;}};
    map<wstring,int,Less> all;
    static wstring path(){return root+L"\\tags.txt";}
    void load(){
        all.clear();auto f=_wfopen(path().c_str(),L"rt, ccs=UTF-8");if(!f)return;
        wchar_t buf[4096];
        while(fgetws(buf,4096,f)&&all.size()<20000){
            buf[wcscspn(buf,L"\r\n")]=0;int n=_wtoi(buf);auto tab=wcschr(buf,L'\t');
            if(tab&&tab[1]&&n>=0&&n<int(size(tagColors)))all[tab+1]=n;
        }
        fclose(f);
    }
    bool save()const{
        wstring tmp=path()+L".tmp";auto f=_wfopen(tmp.c_str(),L"wt, ccs=UTF-8");if(!f)return false;
        bool ok=true;for(auto& [p,n]:all)ok=fputws((to_wstring(n)+L"\t"+p+L"\n").c_str(),f)>=0&&ok;
        ok=fclose(f)==0&&ok;ok=ok&&MoveFileExW(tmp.c_str(),path().c_str(),MOVEFILE_REPLACE_EXISTING);screen::tell(screen::Marks);return ok;
    }
    int of(const wstring& p)const{auto it=all.find(p);return it==all.end()?-1:it->second;}
    void set(const wstring& p,int n){if(n<0)all.erase(p);else all[p]=n;}
    void renamed(const wstring& from,const wstring& to){if(int n=of(from);n>=0){all.erase(from);all[to]=n;}}
};
static Tags tags;
// "Отпуск ##": numbers instead of #, the old name instead of *. "IMG > Фото": one text for another.
static wstring newName(const wstring& old,const wstring& pattern,int number,bool folder=false){
    auto dot=folder?wstring::npos:old.rfind(L'.');if(dot==0)dot=wstring::npos;
    wstring base=old.substr(0,dot),end=dot==wstring::npos?L"":old.substr(dot),out;
    if(auto arrow=pattern.find(L'>');arrow!=wstring::npos){
        auto trim=[](wstring s){while(!s.empty()&&s.back()==L' ')s.pop_back();while(!s.empty()&&s[0]==L' ')s.erase(0,1);return s;};
        auto from=trim(pattern.substr(0,arrow)),to=trim(pattern.substr(arrow+1));
        if(from.empty())return old;
        for(size_t i=0;i<base.size();)
            if(base.size()-i>=from.size()&&sameName(base.substr(i,from.size()),from)){out+=to;i+=from.size();}else out+=base[i++];
        return trim(out)+end;
    }
    bool counted=false;
    for(size_t i=0;i<pattern.size();){
        if(pattern[i]==L'*'){out+=base;i++;}
        else if(pattern[i]==L'#'){
            size_t n=min(pattern.find_first_not_of(L'#',i),pattern.size())-i;auto s=to_wstring(number);
            out+=wstring(n>s.size()?n-s.size():0,L'0')+s;i+=n;counted=true;
        }else out+=pattern[i++];
    }
    if(!counted&&pattern.find(L'*')==wstring::npos)out+=L" "+to_wstring(number); // otherwise all names would be the same
    return out+end;
}
struct Renaming {
    vector<wstring> list,made;  // full paths; made is filled after the work, for the way back
    wstring pattern;
    wstring target(size_t i)const{
        auto old=fileName(list[i]);DWORD a=GetFileAttributesW(list[i].c_str());bool dir=a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY);
        return pattern.empty()?old:newName(old,pattern,int(i)+1,dir);
    }
    // What stands in the way, or nothing.
    static wstring problem(const vector<wstring>& from,const vector<wstring>& to){
        set<wstring,Tags::Less> old(from.begin(),from.end()),fresh;bool change=false;
        for(size_t i=0;i<to.size();i++){
            auto name=fileName(to[i]);
            if(name.empty()||name.find_first_of(L"\\/:*?\"<>|")!=wstring::npos||name.back()==L'.'||name.back()==L' ')return ru(L"Такое имя не разрешает Windows: ")+name;
            if(!fresh.insert(to[i]).second)return ru(L"Два файла получат одно имя: ")+name;
            if(!old.count(to[i])&&exists(to[i]))return ru(L"Такое имя уже занято: ")+name;
            change=change||from[i]!=to[i];
        }
        return change?L"":ru(L"Имена не изменятся.");
    }
    // Through temporary names, so files may also swap their names. A failure puts everything back.
    static bool apply(const vector<wstring>& from,const vector<wstring>& to){
        auto middle=[&](size_t i){return from[i]+L".md-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(i);};
        size_t a=0,b=0;
        while(a<from.size()&&MoveFileW(from[a].c_str(),middle(a).c_str()))a++;
        if(a==from.size())while(b<from.size()&&MoveFileW(middle(b).c_str(),to[b].c_str()))b++;
        if(b==from.size()){for(size_t i=0;i<b;i++)tags.renamed(from[i],to[i]);return true;}
        for(size_t i=0;i<b;i++)MoveFileW(to[i].c_str(),middle(i).c_str());
        for(size_t i=0;i<a;i++)MoveFileW(middle(i).c_str(),from[i].c_str());
        return false;
    }
    vector<wstring> targets()const{
        vector<wstring> to;for(size_t i=0;i<list.size();i++)to.push_back(joined(parentOf(list[i]),target(i)));
        return to;
    }
};
// Looks through a folder on its own thread: what takes the room, or which files are the same.
struct Digger {
    struct Row {wstring path;bool directory=false;unsigned long long bytes=0;int group=0;};
    struct Shared {mutex guard;atomic<unsigned> turn=0;vector<Row> rows;atomic<unsigned long long> seen=0;bool done=false;};
    shared_ptr<Shared> s=make_shared<Shared>();
    vector<Row> rows;bool busy=false;
    template<class F>static void walk(const wstring& folder,const function<bool()>& on,F each,int depth=0){
        WIN32_FIND_DATAW f{};
        HANDLE h=FindFirstFileExW(joined(folder,L"*").c_str(),FindExInfoBasic,&f,FindExSearchNameMatch,nullptr,FIND_FIRST_EX_LARGE_FETCH);
        if(h==INVALID_HANDLE_VALUE)return;
        do{
            // A link may lead back into the same tree.
            if(!wcscmp(f.cFileName,L".")||!wcscmp(f.cFileName,L"..")||(f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))continue;
            auto path=joined(folder,f.cFileName);
            if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){if(depth<60)walk(path,on,each,depth+1);}
            else each(path,(uint64_t(f.nFileSizeHigh)<<32)+f.nFileSizeLow);
        }while(on()&&FindNextFileW(h,&f));
        FindClose(h);
    }
    static vector<Row> room(const wstring& folder,const function<bool()>& on,atomic<unsigned long long>& seen){
        vector<Row> out;atomic<unsigned> quiet=0;WIN32_FIND_DATAW f{};
        HANDLE h=FindFirstFileW(joined(folder,L"*").c_str(),&f);if(h==INVALID_HANDLE_VALUE)return out;
        do{
            if(!wcscmp(f.cFileName,L".")||!wcscmp(f.cFileName,L"..")||(f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))continue;
            Row r{joined(folder,f.cFileName),bool(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY),(uint64_t(f.nFileSizeHigh)<<32)+f.nFileSizeLow};
            if(r.directory){r.bytes=0;walk(r.path,on,[&](auto&,auto n){r.bytes+=n;seen++;});}else seen++;
            out.push_back(move(r));
        }while(on()&&FindNextFileW(h,&f));
        FindClose(h);
        sort(out.begin(),out.end(),[](auto& a,auto& b){return a.bytes>b.bytes;});
        return out;
    }
    // SHA-256 of the beginning or of the whole file. Empty when the file cannot be read.
    static string print(const wstring& path,bool whole,const function<bool()>& on){
        HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        if(f==INVALID_HANDLE_VALUE)return "";
        BCRYPT_HASH_HANDLE hash=nullptr;string out(32,0);vector<BYTE> part(whole?1<<20:65536);DWORD n=0;
        bool ok=BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&hash,nullptr,0,nullptr,0,0)>=0;
        while(ok&&on()&&(ok=ReadFile(f,part.data(),DWORD(part.size()),&n,nullptr))&&n){BCryptHashData(hash,part.data(),n,0);if(!whole)break;}
        ok=ok&&on()&&BCryptFinishHash(hash,reinterpret_cast<PUCHAR>(out.data()),32,0)>=0;
        if(hash)BCryptDestroyHash(hash);
        CloseHandle(f);return ok?out:"";
    }
    static vector<Row> twins(const wstring& folder,const function<bool()>& on,atomic<unsigned long long>& seen){
        map<unsigned long long,vector<wstring>> sizes;
        // Files that OneDrive keeps in the cloud are links as well and are skipped: reading would download them.
        walk(folder,on,[&](auto& path,auto n){if(n)sizes[n].push_back(path);seen++;});
        vector<Row> out;int group=0;
        for(auto it=sizes.rbegin();it!=sizes.rend()&&on();++it)if(it->second.size()>1){
            map<string,vector<wstring>> heads;
            for(auto& p:it->second)if(auto h=print(p,false,on);!h.empty())heads[h].push_back(p);
            for(auto& [h,list]:heads)if(list.size()>1){
                map<string,vector<wstring>> same;
                if(it->first<=65536)same[h]=list;
                else for(auto& p:list)if(auto full=print(p,true,on);!full.empty())same[full].push_back(p);
                for(auto& [k,files]:same)if(files.size()>1){group++;for(auto& p:files)out.push_back({p,false,it->first,group});}
            }
        }
        return out;
    }
    void start(bool same,const wstring& folder,HWND notify,UINT message){
        rows.clear();busy=true;unsigned turn=++s->turn;s->seen=0;
        auto work=[s=s,same,folder,notify,message,turn]{
            auto on=[s,turn]{return s->turn==turn;};
            auto result=same?twins(folder,on,s->seen):room(folder,on,s->seen);
            {lock_guard lock(s->guard);if(!on())return;s->rows=move(result);s->done=true;}
            if(notify)PostMessageW(notify,message,0,0);
        };
        if(!notify){work();receive();return;}
        try{thread(work).detach();}catch(const system_error&){busy=false;}
    }
    void receive(){lock_guard lock(s->guard);if(!exchange(s->done,false))return;rows=move(s->rows);busy=false;}
    void stop(){++s->turn;busy=false;rows.clear();rows.shrink_to_fit();lock_guard lock(s->guard);s->done=false;s->rows.clear();}
};
// What the information panel shows about one file.
struct Details {
    wstring path,kind,made,changed,size,picture;
    static wstring date(FILETIME f){
        SYSTEMTIME u{},t{};if(!f.dwLowDateTime&&!f.dwHighDateTime)return L"—";
        FileTimeToSystemTime(&f,&u);SystemTimeToTzSpecificLocalTime(nullptr,&u,&t);
        return dayMonth(t.wDay,t.wMonth,t.wYear)+L", "+two(t.wHour)+L":"+two(t.wMinute);
    }
    void read(const wstring& p,const FileItem& item){
        if(path==p)return;
        *this={};path=p;size=item.directory?L"":item.sizeText();
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if(GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&a)){made=date(a.ftCreationTime);changed=date(a.ftLastWriteTime);}
        SHFILEINFOW info{};SHGetFileInfoW(p.c_str(),item.directory?FILE_ATTRIBUTE_DIRECTORY:FILE_ATTRIBUTE_NORMAL,&info,sizeof(info),SHGFI_TYPENAME|SHGFI_USEFILEATTRIBUTES);
        kind=info.szTypeName;
        static const PROPERTYKEY dimensions={{0x6444048f,0x4c8b,0x11d1,{0x8b,0x70,0x08,0x00,0x36,0xb1,0x1a,0x03}},13};
        IShellItem2* one=nullptr;PWSTR text=nullptr;
        if(!item.directory&&SUCCEEDED(SHCreateItemFromParsingName(p.c_str(),nullptr,IID_PPV_ARGS(&one)))&&SUCCEEDED(one->GetString(dimensions,&text))&&text)
            for(auto ch=text;*ch;ch++)if(iswdigit(*ch)||*ch==L'x'||*ch==L' ')picture+=*ch==L'x'?L'×':*ch;
        CoTaskMemFree(text);drop(one);
    }
};
// The files chosen in an Explorer window or on the desktop, asked through its public interface.
static vector<wstring> explorerChoice(HWND top){
    vector<wstring> out;IShellWindows* all=nullptr;
    if(FAILED(CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&all))))return out;
    auto read=[&](IDispatch* d,HWND tab){
        IServiceProvider* service=nullptr;IShellBrowser* browser=nullptr;IShellView* view=nullptr;IFolderView2* folder=nullptr;IShellItemArray* chosen=nullptr;HWND own=nullptr;
        if(SUCCEEDED(d->QueryInterface(IID_PPV_ARGS(&service)))&&SUCCEEDED(service->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(&browser)))&&
           (!tab||(SUCCEEDED(browser->GetWindow(&own))&&own==tab))&&SUCCEEDED(browser->QueryActiveShellView(&view))&&
           SUCCEEDED(view->QueryInterface(IID_PPV_ARGS(&folder)))&&folder->GetSelection(FALSE,&chosen)==S_OK){
            DWORD n=0;chosen->GetCount(&n);
            for(DWORD i=0;i<min<DWORD>(n,5000);i++){
                IShellItem* item=nullptr;PWSTR path=nullptr;
                if(SUCCEEDED(chosen->GetItemAt(i,&item))&&SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path)))out.push_back(path);
                CoTaskMemFree(path);drop(item);
            }
        }
        drop(chosen);drop(folder);drop(view);drop(browser);drop(service);
    };
    wchar_t type[32]{};GetClassNameW(top,type,32);
    if(!wcscmp(type,L"CabinetWClass")){
        // Every tab is a window of its own. The one in front comes first.
        HWND tab=FindWindowExW(top,nullptr,L"ShellTabWindowClass",nullptr);long n=0;all->get_Count(&n);
        for(long i=0;i<n&&out.empty();i++){
            VARIANT at{};at.vt=VT_I4;at.lVal=i;IDispatch* d=nullptr;IWebBrowser2* web=nullptr;SHANDLE_PTR w=0;
            if(all->Item(at,&d)==S_OK&&d&&SUCCEEDED(d->QueryInterface(IID_PPV_ARGS(&web)))&&SUCCEEDED(web->get_HWND(&w))&&HWND(w)==top)read(d,tab);
            drop(web);drop(d);
        }
    }else{
        VARIANT place{},none{};place.vt=VT_I4;place.lVal=CSIDL_DESKTOP;long w=0;IDispatch* d=nullptr;
        if(all->FindWindowSW(&place,&none,SWC_DESKTOP,&w,SWFO_NEEDDISPATCH,&d)==S_OK&&d)read(d,nullptr);
        drop(d);
    }
    drop(all);return out;
}
// Is a list of files in front, and not a name being typed?
static bool explorerList(HWND front){
    wchar_t type[64]{};if(!front||!GetClassNameW(front,type,64))return false;
    if(wcscmp(type,L"CabinetWClass")&&wcscmp(type,L"Progman")&&wcscmp(type,L"WorkerW"))return false;
    GUITHREADINFO info{sizeof(info)};if(!GetGUIThreadInfo(GetWindowThreadProcessId(front,nullptr),&info)||!info.hwndFocus)return false;
    GetClassNameW(info.hwndFocus,type,64);
    return !wcscmp(type,L"DirectUIHWND")||!wcscmp(type,L"SysListView32")||!wcscmp(type,L"SHELLDLL_DefView");
}
// The first part of a text file in any of the usual encodings, or nothing when it is not a text.
static bool readText(const wstring& path,wstring& out){
    HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    string raw(24000,0);DWORD n=0;bool ok=ReadFile(f,raw.data(),DWORD(raw.size()),&n,nullptr);CloseHandle(f);raw.resize(n);
    if(!ok)return false;
    if(raw.starts_with("\xff\xfe")){out.assign(reinterpret_cast<const wchar_t*>(raw.data()+2),(n-2)/2);return true;}
    if(raw.find('\0')!=string::npos)return false;
    if(raw.starts_with("\xef\xbb\xbf"))raw.erase(0,3);
    // The last letter may be cut in the middle.
    size_t cut=raw.size();while(n==24000&&cut&&raw.size()-cut<4&&(BYTE(raw[cut-1])&0xc0)==0x80)cut--;
    if(n==24000&&cut)raw.resize(cut-1);
    UINT page=CP_UTF8;int size=MultiByteToWideChar(page,MB_ERR_INVALID_CHARS,raw.data(),int(raw.size()),nullptr,0);
    if(!size&&!raw.empty()){page=CP_ACP;size=MultiByteToWideChar(page,0,raw.data(),int(raw.size()),nullptr,0);}
    out.assign(size,0);MultiByteToWideChar(page,0,raw.data(),int(raw.size()),out.data(),size);return true;
}
// The large look at one file that Space opens.
struct Glance {
    wstring path,text;bool folder=false,readable=false;int inside=0;
    FileItem item;Details details;Thumbs pictures;
    void look(const wstring& p){
        if(p==path)return;
        *this=Glance{.pictures=pictures};path=p;
        WIN32_FILE_ATTRIBUTE_DATA a{};GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&a);
        folder=a.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY;
        item={fileName(p),folder,(uint64_t(a.nFileSizeHigh)<<32)+a.nFileSizeLow};details.read(p,item);
        if(folder){atomic<unsigned> now=0;inside=int(Listing::read(p,now,0).items.size());}
        else readable=readText(p,text);
    }
    void draw(Canvas& c,float w,float h){
        bool dark=prefs.dark;const Color fg=dark?white:ink,muted=dark?0xc1c6d4:0x555868;
        Box outer{14,12,w-28,h-28};
        c.shadow(outer,20,.45f,1.1f);frosted(c,outer,20);
        c.text(item.name,{34,14,w-68,42},16,fg,650);
        c.text(folder?to_wstring(inside)+L" "+plural(inside,ru(L"объект"),ru(L"объекта"),ru(L"объектов")):item.sizeText()+(details.picture.empty()?L"":L"   •   "+details.picture),
            {34,14,w-68,42},13,muted,500,2);
        Box view{28,58,w-56,h-88};
        c.box(view,12,dark?0x101117:white,1);
        if(readable&&!text.empty()){paragraph(c,text,{view.x+20,view.y+14,view.w-40,view.h-28},14,fg);return;}
        auto big=folder?nullptr:pictures.get(path,1000);auto image=big&&big->w?big:pictures.get(path,256);
        if(image&&image->w){
            // A small icon stays small in the middle, a picture fills the room.
            float k=max(image->w,image->h)<300?min(1.f,240.f/max(image->w,image->h)):1;
            float iw=k<1||max(image->w,image->h)<300?240:view.w-20,ih=k<1||max(image->w,image->h)<300?240:view.h-20;
            drawPicture(c,*image,{view.x+(view.w-iw)/2,view.y+(view.h-ih)/2,iw,ih},false);
        }else c.sym(folder?0xe8b7:0xe8a5,view,70,muted,.6f);
        c.text(details.kind+ru(L"   •   Изменён ")+details.changed,{view.x,view.y+view.h-34,view.w,26},12.5f,muted,500,1);
    }
};
static Glance glance;