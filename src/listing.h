#pragma once
#include <atomic>
#include <mutex>
#include <thread>
#include <memory>
struct FileItem {
    wstring name;
    bool directory;
    unsigned long long bytes=0;
    wstring sizeText()const{
        if(directory)return L"—";
        if(bytes<1024)return to_wstring(bytes)+ru(L" Б");
        wchar_t buf[40];
        double v=double(bytes)/1024;
        int unit=0;
        while(v>=1024&&unit<3){++unit;v/=1024;}
        const wchar_t* suffix[]={ru(L"КБ"),ru(L"МБ"),ru(L"ГБ"),ru(L"ТБ")};
        swprintf(buf,40,L"%.1f %ls",v,suffix[unit]);return buf;
    }
};

static wstring archiveOf(const wstring& path);
static bool readArchive(const wstring& path,vector<FileItem>& out);
// At most one directory read at a time. New navigation supersedes both the
// currently enumerated directory and any queued request. Never expose partial lists.
struct Listing {
    struct Batch { vector<FileItem> items;bool failed=false; };
    struct State {
        atomic<unsigned> generation=0;
        mutex guard;
        wstring request;
        bool running=false;
        unsigned done=0;
        Batch result;
    };
    shared_ptr<State> state=make_shared<State>();
    HWND notify=nullptr;
    bool loading=false;
    static Batch read(const wstring& path,const atomic<unsigned>& current,unsigned ticket){
        Batch batch;
        if(path.empty()){batch.failed=true;return batch;}
        if(!archiveOf(path).empty()){
            bool com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
            batch.failed=!readArchive(path,batch.items);if(com)CoUninitialize();
            order(batch.items);return batch;
        }
        WIN32_FIND_DATAW f{};
        auto search=(fs::path(path)/L"*").wstring();
        HANDLE handle=FindFirstFileExW(search.c_str(),FindExInfoBasic,&f,FindExSearchNameMatch,nullptr,0);
        if(handle==INVALID_HANDLE_VALUE){batch.failed=GetLastError()!=ERROR_FILE_NOT_FOUND;return batch;}
        do{
            if(current!=ticket)break;
            if(f.dwFileAttributes&(FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM))continue;
            if(!wcscmp(f.cFileName,L".")||!wcscmp(f.cFileName,L".."))continue;
            batch.items.push_back({f.cFileName,bool(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY),
                (uint64_t(f.nFileSizeHigh)<<32)+f.nFileSizeLow});
        }while(FindNextFileW(handle,&f));
        if(GetLastError()!=ERROR_NO_MORE_FILES)batch.failed=true;
        FindClose(handle);
        if(current==ticket)order(batch.items);
        return batch;
    }
    static void order(vector<FileItem>& items){
        sort(items.begin(),items.end(),[](const auto& a,const auto& b){
            if(a.directory!=b.directory)return a.directory;
            return StrCmpLogicalW(a.name.c_str(),b.name.c_str())<0;
        });
    }
    static void worker(shared_ptr<State> s,HWND hwnd){
        for(;;){
            wstring path;unsigned ticket;
            {
                lock_guard lock(s->guard);
                if(s->request.empty()){s->running=false;return;}
                ticket=s->generation;path=exchange(s->request,{});
            }
            auto result=read(path,s->generation,ticket);
            lock_guard lock(s->guard);
            if(s->generation!=ticket)continue;
            s->result=move(result);s->done=ticket;s->running=false;
            if(hwnd)PostMessageW(hwnd,WM_APP+21,0,0);
            return;
        }
    }
    void cancel(){
        lock_guard lock(state->guard);
        state->generation++;state->request.clear();state->result={};loading=false;
    }
    void start(const wstring& path){
        cancel();if(path.empty())return;
        {
            lock_guard lock(state->guard);
            state->request=path;loading=true;
            if(state->running)return;
            state->running=true;
        }
        if(notify){
            try{thread(worker,state,notify).detach();}
            catch(const system_error&){lock_guard lock(state->guard);state->running=false;loading=false;}
        }else worker(state,nullptr);
    }
    bool receive(vector<FileItem>& result,bool& failed){
        lock_guard lock(state->guard);
        if(!loading||state->generation!=state->done)return false;
        loading=false;result=move(state->result.items);failed=state->result.failed;
        return true;
    }
};
