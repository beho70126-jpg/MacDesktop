#pragma once
#include "desktop.h"
#include <shobjidl.h>
// The installer: the same program under a name with "Setup" in it. It asks how to start and where to live.
namespace setup {
inline wstring programsLink(){
    wchar_t b[MAX_PATH]{};return SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PROGRAMS,nullptr,0,b))?wstring(b)+L"\\MacDesktop.lnk":L"";
}
inline bool makeLink(const wstring& path,const wstring& target){
    IShellLinkW* link=nullptr;IPersistFile* file=nullptr;bool ok=false;
    if(!path.empty()&&SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))){
        link->SetPath(target.c_str());link->SetDescription(L"MacDesktop");
        ok=SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))&&SUCCEEDED(file->Save(path.c_str(),TRUE));
    }
    drop(file);drop(link);return ok;
}
// Asks the running copy to leave and waits until its files are free.
inline bool stopRunning(){
    SetEvent(stopEvent);
    for(int i=0;i<120;i++){
        HANDLE m=OpenMutexW(SYNCHRONIZE,FALSE,L"Local\\MacDesktop.Guard.01");
        if(!m){Sleep(300);ResetEvent(stopEvent);return true;}
        CloseHandle(m);Sleep(100);
    }
    ResetEvent(stopEvent);return false;
}
// The program always gets a folder of its own.
inline wstring ownFolder(wstring s){
    while(s.size()>3&&s.back()==L'\\')s.pop_back();
    auto name=s.substr(s.rfind(L'\\')+1);
    return !_wcsicmp(name.c_str(),L"MacDesktop")?s:s+(s.back()==L'\\'?L"":L"\\")+L"MacDesktop";
}
// The version written in the file of a program, empty for those before 1.3.
inline wstring versionOf(const wstring& path){
    wstring s;auto m=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_AS_DATAFILE);if(!m)return s;
    if(auto r=FindResourceW(m,MAKEINTRESOURCEW(1),MAKEINTRESOURCEW(16))){
        auto p=static_cast<const DWORD*>(LockResource(LoadResource(m,r)));const DWORD n=SizeofResource(m,r)/4;
        for(DWORD i=0;p&&i+3<n;i++)if(p[i]==0xfeef04bd){
            s=to_wstring(HIWORD(p[i+2]))+L"."+to_wstring(LOWORD(p[i+2]));if(int patch=HIWORD(p[i+3]))s+=L"."+to_wstring(patch);break;
        }
    }
    FreeLibrary(m);return s;
}
struct Window {
    static constexpr float width=640,height=520;
    enum {Plain,Early,Folder,Go,Back,Leave,Fix,Update,Erase,More,Speech}; // Speech and further: the languages
    HWND w=nullptr;
    float k=1;
    int hot=-1,held=-1;
    bool early=false,done=false,present=false;
    // An installed program is met with a question: repair, update or remove. fresh: this file is another build.
    bool picking=false,gone=false,fresh=false;int pick=Fix;wstring was;
    bool asking=true,only=false; // the first page asks for the language; only: there is no other page
    wstring folder,error;
    unique_ptr<Canvas> image;
    static Box place(int id){
        if(id>=Speech){int i=id-Speech;return {i%2?326.f:32.f,118+88.f*(i/2),282,76};}
        switch(id){
        case Plain:return {32,104,576,76};
        case Early:return {32,190,576,94};
        case Folder:return {488,322,110,34};
        case Go:return {width-32-170,452,170,42};
        case Back:return {32,452,130,42};
        case Fix:case Update:case Erase:return {32,100+95.f*(id-Fix),576,87};
        case More:return {32,452,190,42};
        default:return {width-46,16,30,30};
        }
    }
    bool offered(int id)const{if(asking||id>=Speech)return asking&&(id>=Speech||id==Go||id==Leave);
        if(id==Leave||id==Go)return true;if(done)return false;
        if(picking)return id==Fix||id==Erase||id==More||(id==Update&&fresh);
        return id<=Folder||(id==Back&&present);}
    int over(float x,float y)const{for(int i=0;i<Speech+LangCount;i++)if(offered(i)&&place(i).has(x,y))return i;return -1;}
    void paint(Canvas& c)const{
        const Color muted=0xaeb3c2,accent=accents[0];
        c.grad({0,0,width,height},0,0x2a2c38,0x15161d,1,1,true);
        c.box({32,26,48,48},13,accent);brand(c,43,37,1.27f,white);
        c.text(only?L"MacDesktop":ru(L"Установка MacDesktop"),{94,24,440,30},22,white,650);c.text(wstring(ru(L"Версия "))+version,{94,52,300,22},13,muted,500);
        if(hot==Leave)c.box(place(Leave),9,white,.12f);
        c.sym(0xe8bb,place(Leave),11,muted);
        auto button=[&](int id,const wchar_t* title,bool main){
            Box b=place(id);c.box(b,b.h/2,main?accent:white,main?1:.10f);if(hot==id)c.box(b,b.h/2,white,held==id?.05f:.12f);
            c.text(title,b,14.5f,white,600,1);
        };
        if(asking){
            for(int i=0;i<LangCount;i++){
                Box b=place(Speech+i);bool on=language()==langOrder[i];
                c.box(b,18,on?accent:white,on?.22f:.06f);if(hot==Speech+i&&!on)c.box(b,18,white,.05f);
                c.box({b.x+.75f,b.y+.75f,b.w-1.5f,b.h-1.5f},17.5f,on?accent:white,on?1:.12f,1.5f);
                c.dot(b.x+30,b.y+b.h/2,9,on?accent:white,on?1:.16f);if(on)c.dot(b.x+30,b.y+b.h/2,3.6f,white);
                c.text(langNames[langOrder[i]],{b.x+54,b.y,b.w-66,b.h},17,white,600);
            }
            c.text(ru(L"Его можно сменить потом: Настройки → Система."),{34,392,574,24},13,muted,450);
            button(Go,ru(L"Дальше"),true);return;
        }
        if(done){
            c.dot(width/2,196,36,0x2fb45a);c.sym(0xe73e,{width/2-30,166,60,60},30,white);
            c.text(ru(L"Готово"),{0,248,width,34},24,white,650,1);
            c.text(gone?ru(L"MacDesktop удалён. Настройки и заметки остались."):early?ru(L"MacDesktop будет запускаться вместе с Windows."):ru(L"MacDesktop есть в меню «Пуск»."),{32,288,width-64,24},15,muted,500,1);
            if(gone){button(Go,ru(L"Закрыть"),true);return;}
            c.text(folder,{32,314,width-64,22},13,muted,450,1);
            c.text(ru(L"Вернуть обычную Windows: держите Ctrl+Alt+Shift+W три секунды"),{32,372,width-64,20},13,muted,450,1);
            if(early)c.text(ru(L"или зажмите Shift при входе. Запасной способ: C:\\Rescue\\rescue.bat"),{32,392,width-64,20},13,muted,450,1);
            button(Go,ru(L"Запустить"),true);return;
        }
        auto card=[&](int id,const wchar_t* title,initializer_list<const wchar_t*> lines){
            Box b=place(id);bool on=picking?pick==id:early==(id==Early);const float seen=offered(id)?1:.45f;
            c.box(b,18,on?accent:white,on?.22f:.06f);if(hot==id&&!on)c.box(b,18,white,.05f);
            c.box({b.x+.75f,b.y+.75f,b.w-1.5f,b.h-1.5f},17.5f,on?accent:white,on?1:.12f,1.5f);
            c.dot(b.x+28,b.y+27,9,on?accent:white,on?1:.16f);if(on)c.dot(b.x+28,b.y+27,3.6f,white);
            c.text(title,{b.x+52,b.y+13,b.w-70,26},16,white,650,0,seen);
            float y=b.y+39;for(auto line:lines){c.text(line,{b.x+52,y,b.w-70,20},13,muted,450,0,seen);y+=19;}
        };
        if(picking){
            const bool here=exists(app)||fresh;
            const wstring next=was.empty()||was==version?wstring(ru(L"Поставит версию "))+version+L".":wstring(ru(L"Сейчас версия "))+was+ru(L", станет ")+version+L".";
            card(Fix,ru(L"Починить"),{ru(L"Заново поставит файлы и ярлык, исправит запись автозапуска."),was==version?L"":(wstring(ru(L"Версия "))+version).c_str()});
            if(fresh)card(Update,ru(L"Обновить"),{next.c_str(),ru(L"Папка и способ запуска останутся прежними.")});
            else card(Update,ru(L"Обновить"),{here?ru(L"Эта версия уже установлена."):ru(L"Файлы программы пропали. Выберите «Починить».")});
            card(Erase,ru(L"Удалить"),{ru(L"Уберёт программу и автозапуск, в том числе из Winlogon."),ru(L"Настройки и заметки останутся.")});
            if(error.empty()){
                c.text(wstring(ru(L"Уже установлена: "))+home,{34,390,574,22},13,muted,500);
                if(early)c.text(ru(L"Запускается вместе с Windows (Winlogon)."),{34,410,574,20},13,muted,450);
            }else c.text(error,{34,392,574,44},13,0xff8a80,550);
            button(Go,pick==Fix?ru(L"Починить"):pick==Update?ru(L"Обновить"):ru(L"Удалить"),true);button(More,ru(L"Режим и папка…"),false);return;
        }
        card(Plain,ru(L"Обычная программа"),{ru(L"Запускаете сами. Автозапуск можно включить потом в настройках.")});
        card(Early,ru(L"Вместе с Windows (Winlogon)"),{ru(L"Открывается сразу при входе, раньше остальных программ."),ru(L"Проводник остаётся: без MacDesktop будет обычная Windows.")});
        c.text(ru(L"Куда установить"),{34,296,300,22},13,muted,550);
        c.box({32,318,576,42},14,white,.07f);c.box({32.5f,318.5f,575,41},13.5f,white,.12f,1);
        c.text(folder,{48,318,428,42},14,white,500);button(Folder,ru(L"Выбрать…"),false);
        c.text(ru(L"Настройки и заметки всегда хранятся в папке AppData и при удалении остаются."),{34,366,574,20},12.5f,muted,450);
        if(!error.empty())c.text(error,{34,396,574,44},13,0xff8a80,550);
        button(Go,ru(L"Установить"),true);if(present)button(Back,ru(L"Назад"),false);
    }
    void redraw(){if(w)InvalidateRect(w,nullptr,FALSE);}
    void choose(){
        IFileOpenDialog* d=nullptr;IShellItem* item=nullptr;PWSTR path=nullptr;
        if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d))))return;
        d->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);d->SetTitle(ru(L"Куда установить MacDesktop"));
        if(SUCCEEDED(d->Show(w))&&SUCCEEDED(d->GetResult(&item))&&SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path))){
            folder=ownFolder(path);CoTaskMemFree(path);error.clear();
        }
        drop(item);drop(d);
    }
    void act(int id){
        if(asking){
            if(id>=Speech){language()=langOrder[id-Speech];if(!only)SetWindowTextW(w,ru(L"Установка MacDesktop"));}
            // Closing the first launch window means that the marked language is fine.
            if((id==Go||(only&&id==Leave))&&!setLanguage(language()))warn(ru(L"Настройки не удалось сохранить."));
            if(only&&(id==Go||id==Leave)){DestroyWindow(w);return;}
            if(id==Go){asking=false;picking=present;pick=fresh?Update:Fix;hot=-1;}
            if(id<Speech&&id!=Leave){redraw();return;}
            if(id>=Speech){redraw();return;}
        }
        if(id==Leave){DestroyWindow(w);return;}
        if(id==Plain||id==Early)early=id==Early;
        if(id==Folder)choose();
        if(id>=Fix&&id<=Erase)pick=id;
        if(id==More||id==Back){picking=id==Back;folder=home;error.clear();hot=-1;}
        if(id==Go&&gone){DestroyWindow(w);return;}
        if(id==Go&&done){
            if(auto h=launch(app,L"")){CloseHandle(h);DestroyWindow(w);}else warn(ru(L"Не удалось запустить MacDesktop."));
            return;
        }
        if(id==Go){
            const bool erase=picking&&pick==Erase;
            if(erase&&MessageBoxW(w,ru(L"Удалить установленные файлы и отключить автозапуск? Данные и копии останутся."),L"MacDesktop",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
            auto old=SetCursor(LoadCursorW(nullptr,IDC_WAIT));error.clear();
            if(!stopRunning())error=ru(L"MacDesktop ещё работает. Выйдите из него и повторите.");
            else if(!erase){
                error=install(folder,early,!picking||pick==Update);done=error.empty();
                if(done)makeLink(programsLink(),app); // without the shortcut the program still works
            }else{
                error=uninstall();done=gone=error.empty();
                if(gone){DeleteFileW(programsLink().c_str());DeleteFileW((root+L"\\folder.txt").c_str());}
            }
            SetCursor(old);
        }
        redraw();
    }
    LRESULT event(UINT msg,WPARAM a,LPARAM b){
        auto at=[&]{return over(short(LOWORD(b))/k,short(HIWORD(b))/k);};
        switch(msg){
        case WM_NCCALCSIZE:return 0;
        case WM_NCHITTEST:{POINT p{short(LOWORD(b)),short(HIWORD(b))};ScreenToClient(w,&p);return over(p.x/k,p.y/k)<0?HTCAPTION:HTCLIENT;}
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);
            if(r.right>1&&r.bottom>1){
                k=r.right/width;if(!image||image->width!=r.right||image->height!=r.bottom)image=make_unique<Canvas>(r.right,r.bottom);
                auto& c=*image;c.begin();{Transform tr(c,::at(0,0,k));paint(c);}
                if(c.end())BitBlt(dc,0,0,r.right,r.bottom,c.dc,0,0,SRCCOPY);
            }
            EndPaint(w,&ps);return 0;}
        case WM_MOUSEMOVE:{if(int id=at();id!=hot){hot=id;redraw();}TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);return 0;}
        case WM_MOUSELEAVE:hot=-1;redraw();return 0;
        case WM_LBUTTONDOWN:held=hot=at();SetCapture(w);redraw();return 0;
        case WM_LBUTTONUP:{int id=held;held=-1;ReleaseCapture();if(id>=0&&id==at())act(id);else redraw();return 0;}
        case WM_KEYDOWN:
            if(a==VK_ESCAPE)act(Leave);
            else if(a==VK_RETURN)act(Go);
            else if(asking&&a>=VK_LEFT&&a<=VK_DOWN){
                int i=int(find(begin(langOrder),end(langOrder),language())-begin(langOrder)),to=i+(a==VK_LEFT?-1:a==VK_RIGHT?1:a==VK_UP?-2:2);
                if(to>=0&&to<LangCount)act(Speech+to);
            }
            else if(picking&&!done&&(a==VK_UP||a==VK_DOWN)){
                const int step=a==VK_UP?-1:1;int to=pick+step;if(to==Update&&!fresh)to+=step;
                if(to>=Fix&&to<=Erase)act(to);
            }
            else if(!asking&&!done&&(a==VK_UP||a==VK_DOWN))act(a==VK_UP?Plain:Early);
            return 0;
        case WM_DESTROY:PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(w,msg,a,b);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM a,LPARAM b){
        if(msg==WM_NCCREATE){auto self=(Window*)((CREATESTRUCTW*)b)->lpCreateParams;self->w=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(self));}
        auto self=(Window*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
        return self?self->event(msg,a,b):DefWindowProcW(hwnd,msg,a,b);
    }
    // What is installed already. Winlogon remembers the folder even when the note about it or the files are lost.
    void look(){
        auto from=startedFrom(true);early=!from.empty();if(!early)from=startedFrom(false);
        if(!exists(app)&&!from.empty())live(from);
        folder=home;present=!from.empty()||exists(app)||exists(guard)||exists(home+L"\\installed-01");
        fresh=exists(app)&&!sameBuild(exe,app);was=versionOf(app);
    }
    int run(){
        CoInitialize(nullptr);startGraphics();look();
        WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"MacDesktop.Setup";
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(10));RegisterClassW(&wc);
        RECT desk{};SystemParametersInfoW(SPI_GETWORKAREA,0,&desk,0);
        float scale=min(GetDpiForSystem()/96.f,(desk.bottom-desk.top)/(height+40));int x=lround(width*scale),y=lround(height*scale);
        CreateWindowExW(0,wc.lpszClassName,only?L"MacDesktop":ru(L"Установка MacDesktop"),WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
            (desk.left+desk.right-x)/2,(desk.top+desk.bottom-y)/2,x,y,nullptr,nullptr,wc.hInstance,this);
        if(!w)return 1;
        int round=2;DwmSetWindowAttribute(w,33,&round,sizeof(round));ShowWindow(w,SW_SHOW);SetForegroundWindow(w);
        MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
        image.reset();stopGraphics();CoUninitialize();return 0;
    }
};
}
