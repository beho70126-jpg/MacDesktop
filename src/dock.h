#pragma once
#include <set>
#include <filesystem>
#include "thumbs.h"
// What lies in the dock: the built-in items, the user's own programs and the dividers.
// The last place always belongs to the bin. Programs that are open but not pinned are guests:
// they stand after the pinned ones, leave with their last window and are never written down.
constexpr int mostIcons=72,mostPins=40,mostGroups=6,Divider=-1;
struct Pin {
    wstring target; // what is opened: a program, a shortcut or shell:AppsFolder\...
    wstring exe;    // the program file, to recognise its windows. Empty for Store apps
    wstring name;
};
static vector<Pin> pins; // items Count, Count+1, ...
static vector<int> order=[]{vector<int> all;for(int i=0;i<Count;i++)all.push_back(i);return all;}();
// Compares names the way Windows does, Russian letters included.
static bool sameName(const wstring& a,const wstring& b){return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;}
static Thumbs dockPics;
static int pinPixels=128; // large icons of programs need larger pictures
static array<bool,mostIcons> running{};
static array<int,mostIcons> badges{};
static const wchar_t* const setNames[]={ru(L"Обычный"),ru(L"Игры"),ru(L"Учёба")};
static set<int> guests;
static int leftEnd(){return int(order.size())-1;}
static bool inDock(int id){return find(order.begin(),order.end(),id)!=order.end();}
static int pinEnd(){int n=leftEnd();while(n>0&&guests.count(order[n-1]))n--;return n;}
static wstring itemName(int id){
    if(id<0)return L"";
    return id<Count?wstring(names[id]):id-Count<int(pins.size())?pins[id-Count].name:L"";
}
static wstring fileName(const wstring& path){
    auto at=path.find_last_of(L"\\/");return at==wstring::npos?path:path.substr(at+1);
}
static wstring stem(const wstring& path){
    auto name=fileName(path);auto dot=name.rfind(L'.');return dot==wstring::npos||!dot?name:name.substr(0,dot);
}
static bool hasEnding(const wstring& s,const wchar_t* end){
    size_t n=wcslen(end);return s.size()>=n&&!_wcsicmp(s.c_str()+s.size()-n,end);
}
static void defaultOrder(){
    pins.clear();order.clear();guests.clear();
    for(int i=0;i<Count;i++)order.push_back(i);
}
static wstring dockFile(int set){return root+L"\\dock"+(set?L"-"+to_wstring(set):L"")+L".txt";}
// One line for each place: "i 5", "s", or "p target<tab>program<tab>name".
static bool readDock(const vector<wstring>& lines){
    vector<int> left;vector<Pin> own;int groups=0;
    for(auto& line:lines){
        if(line.starts_with(L"i ")){
            int id=_wtoi(line.c_str()+2);
            if(id>=0&&id<Bin&&find(left.begin(),left.end(),id)==left.end())left.push_back(id);
        }else if(line==L"s"){if(groups++<mostGroups)left.push_back(Divider);}
        else if(line.starts_with(L"p ")&&own.size()<mostPins){
            auto a=line.find(L'\t'),b=a==wstring::npos?a:line.find(L'\t',a+1);
            if(b==wstring::npos||a<3)continue;
            left.push_back(Count+int(own.size()));own.push_back({line.substr(2,a-2),line.substr(a+1,b-a-1),line.substr(b+1)});
        }
    }
    if(left.empty())return false;
    left.push_back(Bin);
    order=move(left);pins=move(own);guests.clear();return true;
}
static bool loadOrder(int set=0){
    if(auto f=_wfopen(dockFile(set).c_str(),L"rt, ccs=UTF-8")){
        vector<wstring> lines;wchar_t buf[4096];
        while(fgetws(buf,4096,f)&&lines.size()<200){
            wstring line=buf;while(!line.empty()&&(line.back()==L'\n'||line.back()==L'\r'))line.pop_back();
            lines.push_back(line);
        }
        fclose(f);
        if(readDock(lines))return true;
    }
    if(set)return false;
    defaultOrder();
    // The file of the versions before 0.14.
    if(auto f=_wfopen((root+L"\\order.txt").c_str(),L"rb")){
        array<bool,Count> used{};
        for(int i=0;i<Downloads;i++){
            int j;
            if(fscanf(f,"%d",&j)!=1||j<0||j>=Downloads||used[j]){defaultOrder();break;}
            used[j]=true;order[i]=j;
        }
        fclose(f);
    }
    return true;
}
static void saveOrder(int set=0){
    wstring path=dockFile(set),tmp=path+L".tmp";
    if(auto f=_wfopen(tmp.c_str(),L"wt, ccs=UTF-8")){
        bool ok=true;
        for(int i=0;i<leftEnd();i++){
            int id=order[i];if(guests.count(id))continue;
            wstring line=id<0?L"s":L"i "+to_wstring(id);
            if(id>=Count){auto& p=pins[id-Count];line=L"p "+p.target+L"\t"+p.exe+L"\t"+p.name;}
            ok=fputws((line+L"\n").c_str(),f)>=0&&ok;
        }
        if(fclose(f)==0&&ok)MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING);
        screen::tell(screen::Order);
    }
}
// Takes one place out. The numbers of the later pins move down by one.
static void removeItem(int index){
    if(index<0||index>=leftEnd())return;
    int id=order[index];order.erase(order.begin()+index);guests.erase(id);
    if(id>=Count){
        pins.erase(pins.begin()+(id-Count));
        for(auto& other:order)if(other>id)other--;
        set<int> rest;for(int g:guests)rest.insert(g>id?g-1:g);
        guests=move(rest);
    }
}
static bool addPin(Pin p,int index){
    if(pins.size()>=mostPins||p.target.empty()||p.name.empty())return false;
    for(int i=0;i<int(pins.size());i++)if(sameName(pins[i].target,p.target)||(!p.exe.empty()&&sameName(pins[i].exe,p.exe))){
        int id=Count+i;if(!guests.count(id))return false;
        // It is open already: from now on it stays.
        pins[i]=move(p);guests.erase(id);erase(order,id);order.insert(order.begin()+clamp(index,0,pinEnd()),id);return true;
    }
    for(auto* s:{&p.target,&p.exe,&p.name})for(auto& ch:*s)if(ch<32)ch=L' '; // the file is made of lines and tabs
    pins.push_back(move(p));
    order.insert(order.begin()+clamp(index,0,leftEnd()),Count+int(pins.size())-1);
    return true;
}
// A program or a shortcut that was dropped on the dock.
static Pin pinFor(const wstring& path){
    Pin p{path,L"",stem(path)};
    if(hasEnding(path,L".exe")){p.exe=path;return p;}
    IShellLinkW* link=nullptr;IPersistFile* file=nullptr;
    if(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))&&
       SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))&&SUCCEEDED(file->Load(path.c_str(),STGM_READ))){
        wchar_t to[MAX_PATH]{},args[8]{};
        if(link->GetPath(to,MAX_PATH,nullptr,0)==S_OK&&hasEnding(to,L".exe"))p.exe=to;
        // A shortcut with arguments must be kept, because its original may be deleted later.
        if(!p.exe.empty()&&SUCCEEDED(link->GetArguments(args,8))&&!*args)p.target=p.exe;
        else{
            CreateDirectoryW((root+L"\\Dock").c_str(),nullptr);
            wstring copy=root+L"\\Dock\\"+fileName(path);
            if(CopyFileW(path.c_str(),copy.c_str(),FALSE))p.target=copy;
        }
    }
    drop(file);drop(link);return p;
}
// A program from the list of the Win menu.
static Pin pinForApp(const wstring& id,const wstring& name){
    Pin p{L"shell:AppsFolder\\"+id,L"",name};
    static const PROPERTYKEY target={{0xb9b4b3fc,0x2b51,0x4a42,{0xb5,0xd8,0x32,0x41,0x46,0xaf,0xcf,0x25}},2};
    IShellItem2* item=nullptr;PWSTR value=nullptr;
    if(SUCCEEDED(SHCreateItemFromParsingName(p.target.c_str(),nullptr,IID_PPV_ARGS(&item)))&&
       SUCCEEDED(item->GetString(target,&value))&&value&&hasEnding(value,L".exe"))p.exe=value;
    CoTaskMemFree(value);drop(item);return p;
}
// The programs that the user has pinned to the taskbar of Windows, in the same order. Read only.
static wstring programName(const wstring& path){
    DWORD none=0,size=GetFileVersionInfoSizeW(path.c_str(),&none);vector<BYTE> data(size);
    struct Tongue {WORD language,page;}* tongue=nullptr;UINT n=0;wchar_t* text=nullptr;
    if(size&&GetFileVersionInfoW(path.c_str(),0,size,data.data())&&VerQueryValueW(data.data(),L"\\VarFileInfo\\Translation",(void**)&tongue,&n)&&n>=sizeof(Tongue)){
        wchar_t key[80];swprintf(key,80,L"\\StringFileInfo\\%04x%04x\\FileDescription",tongue->language,tongue->page);
        if(VerQueryValueW(data.data(),key,(void**)&text,&n)&&n>1&&n<60)return text;
    }
    return stem(path);
}
// The file of a program by the name of its lost shortcut, from the list that Windows keeps for "Run".
static wstring installedApp(const wstring& name){
    for(HKEY root:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){
        const wstring base=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\";wchar_t key[128];
        HKEY list=nullptr;if(RegOpenKeyExW(root,base.c_str(),0,KEY_READ,&list))continue;
        wstring out;
        for(DWORD i=0,n=128;out.empty()&&!RegEnumKeyExW(list,i,key,&n,nullptr,nullptr,nullptr,nullptr);i++,n=128){
            wchar_t raw[MAX_PATH]{};DWORD size=sizeof(raw);
            if(RegGetValueW(root,(base+key).c_str(),nullptr,RRF_RT_REG_SZ,nullptr,raw,&size))continue;
            wstring path=raw;if(path.size()>2&&path[0]==L'"')path=path.substr(1,path.find(L'"',1)-1);
            // The name may have a stray letter in front.
            if(auto real=programName(path);exists(path)&&real.size()>2&&name.size()<=real.size()+1&&hasEnding(name,real.c_str()))out=path;
        }
        RegCloseKey(list);if(!out.empty())return out;
    }
    return L"";
}
static vector<Pin> taskbarPins(){
    vector<Pin> out;DWORD size=0;const wchar_t* key=L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Taskband";
    if(RegGetValueW(HKEY_CURRENT_USER,key,L"Favorites",RRF_RT_REG_BINARY,nullptr,nullptr,&size)||size<8||size>1<<20)return out;
    vector<BYTE> raw(size);if(RegGetValueW(HKEY_CURRENT_USER,key,L"Favorites",RRF_RT_REG_BINARY,nullptr,raw.data(),&size))return out;
    vector<wstring> places;
    for(auto id:{FOLDERID_UserPinned,FOLDERID_Programs,FOLDERID_CommonPrograms}){PWSTR p=nullptr;if(SUCCEEDED(SHGetKnownFolderPath(id,0,nullptr,&p)))places.push_back(p);CoTaskMemFree(p);}
    if(!places.empty())places[0]+=L"\\TaskBar";
    // The format is not described, but the names of shortcuts and Store apps stand there as plain text.
    map<size_t,Pin> found;
    for(size_t shift=0;shift<2;shift++){
        wstring text((raw.size()-shift)/2,0);memcpy(text.data(),raw.data()+shift,text.size()*2);
        for(size_t i=0;i<text.size();){
            size_t j=i;while(j<text.size()&&text[j]>=32&&text[j]<0x2000&&(iswalnum(text[j])||wcschr(L" .-_!()+&'",text[j])))j++;
            wstring word=text.substr(i,j-i);const size_t at=i*2+shift;i=max(j,i)+1;
            if(word.size()<5)continue;
            if(auto mark=word.find(L'!');mark!=wstring::npos&&word.find(L'_')<mark&&word.size()<200){
                IShellItem* item=nullptr;PWSTR name=nullptr;
                if(SUCCEEDED(SHCreateItemFromParsingName((L"shell:AppsFolder\\"+word).c_str(),nullptr,IID_PPV_ARGS(&item)))&&SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY,&name)))
                    found[at]={L"shell:AppsFolder\\"+word,L"",name};
                CoTaskMemFree(name);drop(item);continue;
            }
            if(!hasEnding(word,L".lnk"))continue;
            // The first letters may belong to the binary data in front of the name.
            bool done=false;
            for(size_t cut=0;cut<2&&!done;cut++)for(auto& place:places){
                error_code e;wstring name=word.substr(cut);
                for(filesystem::recursive_directory_iterator it(place,filesystem::directory_options::skip_permission_denied,e),end;!e&&it!=end;it.increment(e))
                    if(sameName(it->path().filename().wstring(),name)){found[at]=pinFor(it->path().wstring());done=true;break;}
                if(done)break;
            }
            // The shortcut is gone, but the program may still be there.
            if(!done)if(auto exe=installedApp(stem(word));!exe.empty())found[at]={exe,exe,programName(exe)};
        }
    }
    for(auto& [at,p]:found){
        if(sameName(fileName(p.exe),L"explorer.exe")||sameName(stem(p.target),L"File Explorer")||sameName(stem(p.target),ru(L"Проводник")))continue; // Files is there already
        if(none_of(out.begin(),out.end(),[&](auto& o){return sameName(o.target,p.target)||(!p.exe.empty()&&sameName(o.exe,p.exe));})&&out.size()<14)out.push_back(p);
    }
    return out;
}
static void freshOrder(){
    pins.clear();guests.clear();order={Files,Apps,Bin};
    for(auto& p:taskbarPins())addPin(move(p),leftEnd());
}
// "(3) Discord" or "Telegram (5)": the only count another program shows to everybody.
static int unread(const wstring& title,const wstring& name){
    size_t at=wstring::npos;
    if(title.starts_with(L"("))at=1;
    else if(title.starts_with(name+L" ("))at=name.size()+2;
    if(at==wstring::npos)return 0;
    int n=0;size_t from=at;
    while(at<title.size()&&iswdigit(title[at])&&n<100000)n=n*10+(title[at++]-L'0');
    if(at>from&&at<title.size()&&title[at]==L'+')at++;
    return at>from&&at<title.size()&&title[at]==L')'?n:0;
}
static bool browser(const wstring& exe){
    for(auto name:{L"chrome.exe",L"msedge.exe",L"firefox.exe",L"opera.exe",L"browser.exe",L"brave.exe",L"vivaldi.exe"})
        if(!_wcsicmp(fileName(exe).c_str(),name))return true;
    return false;
}
// Where the drawing lies inside the icon, in parts of its size, and whether it is a filled square.
struct IconShape {float x=0,y=0,w=1,h=1;bool full=false;Color edge=white;};
static IconShape iconShape(const Picture& p){
    IconShape s;int l=p.w,t=p.h,r=-1,b=-1;
    auto alpha=[&](int x,int y){return p.px[(size_t(y)*p.w+x)*4+3];};
    for(int y=0;y<p.h;y++)for(int x=0;x<p.w;x++)if(alpha(x,y)>40){l=min(l,x);r=max(r,x);t=min(t,y);b=max(b,y);}
    if(r<l||b<t)return s;
    int w=r-l+1,h=b-t+1;s.x=float(l)/p.w;s.y=float(t)/p.h;s.w=float(w)/p.w;s.h=float(h)/p.h;
    if(abs(w-h)>w/12)return s;
    // Rounded corners take a few percent, a circle more than a fifth.
    size_t solid=0;for(int y=t;y<=b;y++)for(int x=l;x<=r;x++)solid+=alpha(x,y)>200;
    if(solid<size_t(w)*h*86/100)return s;
    // One quiet colour along the sides is needed to fill the corners.
    double sum[3]{},square=0;int n=0;
    auto take=[&](int x,int y){auto q=&p.px[(size_t(y)*p.w+x)*4];if(q[3]<200)return;for(int j=0;j<3;j++)sum[j]+=q[j];square+=q[0]*q[0]+q[1]*q[1]+q[2]*q[2];n++;};
    int in=max(1,w/20);for(int j=w/4;j<w*3/4;j++){take(l+j,t+in);take(l+j,b-in);take(l+in,min(b,t+j));take(r-in,min(b,t+j));}
    if(!n)return s;
    double mean=0;for(double v:sum)mean+=v/n*v/n;
    s.full=square/n-mean<9000;s.edge=Color(int(sum[2]/n)<<16|int(sum[1]/n)<<8|int(sum[0]/n));return s;
}
static void itemIcon(Canvas& c,int id,float x,float y,float d){
    if(id<Count){icon(c,id,x,y,d);return;}
    if(id-Count>=int(pins.size()))return;
    auto& p=pins[id-Count];float r=d*13/56;
    auto picture=dockPics.get(p.target,pinPixels);
    c.box({x,y+d*.035f,d,d},r,0,.17f);
    if(picture&&picture->w){
        // A square icon fills the whole tile. Any other shape stands on a white one.
        auto shape=iconShape(*picture);
        if(shape.full){
            c.box({x,y,d,d},r,shape.edge);
            float k=d/(picture->w*shape.w)*1.04f;
            c.clipped({x,y,d,d},r,[&]{drawPicture(c,*picture,{x+d/2-(shape.x+shape.w/2)*picture->w*k,y+d/2-(shape.y+shape.h/2)*picture->h*k,picture->w*k,picture->h*k},false);});
        }else{
            c.grad({x,y,d,d},r,0xffffff,0xe6eaf3);
            float k=d*.76f/max(picture->w*shape.w,picture->h*shape.h);
            c.clipped({x,y,d,d},r,[&]{drawPicture(c,*picture,{x+d/2-(shape.x+shape.w/2)*picture->w*k,y+d/2-(shape.y+shape.h/2)*picture->h*k,picture->w*k,picture->h*k},false);});
        }
    }else{
        c.grad({x,y,d,d},r,0x7f8cff,0x4a55c8,1,1,true);
        c.text(p.name.substr(0,1),{x,y,d,d},d*.45f,white,650,1);
    }
    c.box({x+.6f,y+.6f,d-1.2f,d-1.2f},r-.5f,white,.5f,1.2f);
}
