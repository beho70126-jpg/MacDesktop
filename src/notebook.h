#pragma once
#include <set>
#include <ctime>
#include <cwctype>
#include <commdlg.h>

namespace notes {
struct Entry {
    wstring title,body;
    uint32_t folder=0;
    bool pinned=false,trash=false;
    int64_t changed=time(nullptr),removed=0;
    string rich; // RTF of the body. The plain text stays authoritative.
    wstring heading()const{return title.empty()?ru(L"Новая заметка"):title;}
    wstring excerpt()const{
        auto begin=body.find_first_not_of(L" \r\n\t");
        if(begin==wstring::npos)return ru(L"Нет текста");
        auto end=body.find_first_of(L"\r\n",begin);
        return body.substr(begin,min<size_t>(140,end-begin));
    }
    set<wstring> tags()const{
        set<wstring> result;
        auto scan=[&](const wstring& s){
            for(size_t i=0;i<s.size()&&result.size()<64;i++){
                if(s[i]!=L'#')continue;
                size_t start=i++;
                while(i<s.size()&&i-start<32&&!iswspace(s[i])&&
                    !wcschr(L"#.,:;!?[](){}<>/\\\"'",s[i]))++i;
                if(i>start+1)result.insert(s.substr(start,i-start));
                --i;
            }
        };
        scan(title);scan(body);return result;
    }
};
static bool atomicWrite(const wstring& path,const void* data,DWORD bytes){
    auto temp=path+L".tmp-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64());
    auto h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;
    bool ok=WriteFile(h,data,bytes,&n,nullptr)&&n==bytes&&FlushFileBuffers(h);
    CloseHandle(h);
    if(ok&&MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    DeleteFileW(temp.c_str());return false;
}
struct Book {
    static constexpr size_t limit=64*1024*1024,richLimit=8*1024*1024;
    static constexpr int keepDays=30;
    vector<wstring> folders{ru(L"Заметки")};
    vector<Entry> items;
    int current=-1,group=-1,scroll=0;
    wstring query,tag;
    bool dirty=false,failed=false;
    // Each local snapshot is length-prefixed UTF-16. Read and validate fully before use.
    static wstring dir(){return root+L"\\Notes";}
    static wstring path(){return dir()+L"\\notebook.mdn";}
    bool load(){
        auto h=CreateFileW(path().c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        if(h==INVALID_HANDLE_VALUE){
            auto error=GetLastError();return error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND;
        }
        LARGE_INTEGER size{};
        if(!GetFileSizeEx(h,&size)||size.QuadPart<12||size.QuadPart>int64_t(limit)){CloseHandle(h);return false;}
        vector<BYTE> data(size.QuadPart);
        DWORD read=0;bool ok=ReadFile(h,data.data(),DWORD(data.size()),&read,nullptr)&&read==data.size();
        CloseHandle(h);if(!ok)return false;
        size_t p=0;
        auto number=[&](auto& v){
            if(sizeof(v)>data.size()-p)return false;
            memcpy(&v,data.data()+p,sizeof(v));p+=sizeof(v);return true;
        };
        auto str=[&](wstring& value,size_t maxLen){
            uint32_t n=0;
            if(!number(n)||n>maxLen||2*n>data.size()-p)return false;
            value.resize(n);if(n)memcpy(value.data(),data.data()+p,2*n);p+=2*n;
            return value.find(wchar_t(0))==wstring::npos;
        };
        Book copy;copy.folders.clear();
        uint32_t mark=0,groups=0,count=0;
        if(!number(mark)||(mark!=0x314e444d&&mark!=0x324e444d)||!number(groups)||groups<1||groups>64||
           !number(count)||count>10000)return false;
        for(uint32_t j=0;j<groups;j++){
            wstring name;if(!str(name,60)||name.empty())return false;
            copy.folders.push_back(j?name:follow(name,L"Заметки"));
        }
        for(uint32_t i=0;i<count;i++){
            Entry e;uint32_t flags=0;
            if(!number(flags)||flags>3||!number(e.folder)||e.folder>=groups||
                !number(e.changed)||e.changed<0||e.changed>32503680000LL||
                !str(e.title,240)||!str(e.body,1000000))return false;
            e.pinned=(flags&1);e.trash=(flags&2);
            if(mark==0x324e444d){
                uint32_t n=0;
                if(!number(e.removed)||!number(n)||n>richLimit||n>data.size()-p)return false;
                e.rich.assign((const char*)data.data()+p,n);p+=n;
            }else if(e.trash)e.removed=time(nullptr);copy.items.push_back(move(e));
        }
        if(p!=data.size())return false;
        *this=move(copy);
        auto old=time(nullptr)-keepDays*86400LL;
        dirty=erase_if(items,[old](auto& e){return e.trash&&e.removed<old;})>0;
        choose();return true;
    }
    wstring backedUp;
    bool backup(){
        SYSTEMTIME now{};GetLocalTime(&now);
        wstring date=to_wstring(now.wYear)+two(now.wMonth)+two(now.wDay);
        if(date==backedUp||!exists(path()))return true;
        wstring name=dir()+L"\\snapshot-"+date+L".mdn";
        if(!exists(name)&&!CopyFileW(path().c_str(),name.c_str(),TRUE))return false;
        backedUp=date;
        WIN32_FIND_DATAW file{};
        HANDLE handle=FindFirstFileW((dir()+L"\\snapshot-????????.mdn").c_str(),&file);
        if(handle==INVALID_HANDLE_VALUE)return true;
        vector<wstring> names;
        do{
            wstring item=file.cFileName;
            if(item.size()==21&&item.find(L"snapshot-")==0&&item.substr(17)==L".mdn"&&
               item.find_first_not_of(L"0123456789",9)==17&&!(file.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))names.push_back(item);
        }while(FindNextFileW(handle,&file));
        FindClose(handle);
        sort(names.begin(),names.end());
        for(size_t j=7;j<names.size();++j)DeleteFileW((dir()+L"\\"+names[j-7]).c_str());
        return true;
    }
    bool backupFailed=false;
    bool save(bool recovery=false){
        if(!dirty)return true;
        failed=true;
        if(folders.empty()||folders.size()>64||items.size()>10000)return false;
        vector<BYTE> bytes;
        auto append=[&](const void* data,size_t n){
            auto p=static_cast<const BYTE*>(data);bytes.insert(bytes.end(),p,p+n);
        };
        auto integer=[&](uint32_t v){append(&v,4);};
        auto str=[&](const wstring& s){integer(s.size());append(s.data(),s.size()*2);};
        integer(0x324e444d);integer(folders.size());integer(items.size());
        for(auto& name:folders)str(name);
        for(auto& e:items){
            if(e.title.size()>240||e.body.size()>1000000||e.folder>=folders.size())return false;
            integer(e.pinned+2*e.trash);integer(e.folder);append(&e.changed,8);str(e.title);str(e.body);
            append(&e.removed,8);
            bool keep=e.rich.size()<=richLimit;
            integer(keep?e.rich.size():0);if(keep)append(e.rich.data(),e.rich.size());
            if(bytes.size()>limit)return false;
        }
        if(!CreateDirectoryW(dir().c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
        if(recovery){
            wstring copy=dir()+L"\\recovery-"+to_wstring(time(nullptr))+L"-"+to_wstring(GetTickCount64())+L".mdn";
            return !exists(copy)&&atomicWrite(copy,bytes.data(),DWORD(bytes.size()));
        }
        backupFailed=!backup();
        if(!atomicWrite(path(),bytes.data(),DWORD(bytes.size())))return false;
        dirty=failed=false;return true;
    }
    Entry* selected(){return current>=0&&current<int(items.size())?&items[current]:nullptr;}
    vector<int> visible()const{
        vector<int> ids;
        for(int i=0;i<int(items.size());++i){
            auto& e=items[i];
            if(e.trash!=(group==-2)||(group>=0&&group!=int(e.folder)))continue;
            if(!tag.empty()&&!e.tags().contains(tag))continue;
            if(!query.empty()&&!StrStrIW(e.title.c_str(),query.c_str())&&!StrStrIW(e.body.c_str(),query.c_str()))continue;
            ids.push_back(i);
        }
        stable_sort(ids.begin(),ids.end(),[&](int a,int b){
            auto& x=items[a];auto& y=items[b];
            return x.pinned!=y.pinned?x.pinned:x.changed!=y.changed?x.changed>y.changed:a>b;
        });
        return ids;
    }
    void choose(){
        scroll=0;auto ids=visible();current=ids.empty()?-1:ids.front();
    }
    void add(){
        if(group<0)group=-1;
        tag.clear();query.clear();scroll=0;
        Entry e;e.folder=max(0,group);
        items.push_back(move(e));current=int(items.size())-1;dirty=true;
    }
    bool folder(const wstring& name){
        if(name.empty()||name.size()>60||folders.size()>=64)return false;
        if(taken(name))return false;
        folders.push_back(name);group=int(folders.size())-1;
        tag.clear();query.clear();choose();dirty=true;return true;
    }
    void toggleTrash(){
        auto e=selected();if(!e)return;
        e->trash=!e->trash;e->removed=e->trash?time(nullptr):0;dirty=true;choose();
    }
    bool taken(const wstring& name,int except=-1)const{
        for(int i=0;i<int(folders.size());i++)
            if(i!=except&&CompareStringOrdinal(folders[i].c_str(),-1,name.c_str(),-1,TRUE)==CSTR_EQUAL)return true;
        return false;
    }
    bool rename(int i,const wstring& name){
        if(i<0||i>=int(folders.size())||name.empty()||name.size()>60||taken(name,i))return false;
        folders[i]=name;return dirty=true;
    }
    // The notes move to the first folder, which always exists.
    void removeFolder(int i){
        if(i<1||i>=int(folders.size()))return;
        for(auto& e:items)if(int(e.folder)>=i)e.folder=int(e.folder)==i?0:e.folder-1;
        folders.erase(folders.begin()+i);group=-1;tag.clear();dirty=true;choose();
    }
    void erase(int i){
        if(i<0||i>=int(items.size())||!items[i].trash)return;
        items.erase(items.begin()+i);dirty=true;choose();
    }
    void emptyTrash(){dirty|=erase_if(items,[](auto& e){return e.trash;})>0;choose();}
    bool exportTo(const wstring& filename,bool md){
        auto e=selected();if(!e)return false;
        wstring value=L"\n"+e->body;
        if(md)for(auto [from,to]:{pair{L"\n☐  ",L"\n- [ ] "},{L"\n☑  ",L"\n- [x] "},{L"\n•  ",L"\n- "}})
            for(size_t p=0;(p=value.find(from,p))!=wstring::npos;p+=wcslen(to))value.replace(p,4,to);
        value=(md?L"# ":L"")+e->heading()+L"\r\n\r\n"+value.substr(1);
        int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.c_str(),int(value.size()),nullptr,0,nullptr,nullptr);
        if(n<=0)return false;
        string data(n,0);WideCharToMultiByte(CP_UTF8,0,value.c_str(),int(value.size()),data.data(),n,nullptr,nullptr);
        return atomicWrite(filename,data.data(),n);
    }
};
}
