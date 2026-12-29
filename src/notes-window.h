#pragma once
#include <richedit.h>
#include "menu.h"
namespace notes {
struct Window : View {
    HWND w=nullptr,heading=nullptr,text=nullptr,findBox=nullptr,folderInput=nullptr;
    HFONT normal=nullptr,large=nullptr,small=nullptr;
    HBRUSH paper=nullptr,field=nullptr;
    float k=1;
    bool binding=false,dark=false;
    unique_ptr<Canvas> image;
    int delta=0,editing=-1;
    bool stale=false;
    HWND lastEdit=nullptr;
    motion::Tween appear;
    void animate(){
        double now=motion::now();
        if(appear.active(now)&&motion::options.panels&&!IsIconic(w)){
            BYTE alpha=BYTE(1+254*motion::smooth(appear.progress(now)));
            SetLayeredWindowAttributes(w,0,alpha,LWA_ALPHA);
        }else{
            KillTimer(w,2);
            SetLayeredWindowAttributes(w,0,255,LWA_ALPHA);
            SetWindowLongPtrW(w,GWL_EXSTYLE,GetWindowLongPtrW(w,GWL_EXSTYLE)&~LONG_PTR(WS_EX_LAYERED));
            RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
        }
    }
    bool active()const{return w&&IsWindowVisible(w);}
    void redraw(){if(w)InvalidateRect(w,nullptr,FALSE);}
    static wstring read(HWND child){
        // RichEdit counts a line break as one character but returns two.
        int len=GetWindowTextLengthW(child)*2+2;wstring out(len,0);
        out.resize(GetWindowTextW(child,out.data(),len));return out;
    }
    // Paragraphs as RichEdit indexes them: a single \r per break.
    wstring raw()const{
        GETTEXTLENGTHEX q{GTL_NUMCHARS|GTL_PRECISE,1200};
        int n=int(SendMessageW(text,EM_GETTEXTLENGTHEX,WPARAM(&q),0));
        wstring s(max(0,n)+1,0);
        GETTEXTEX g{DWORD(s.size()*2),GT_DEFAULT,1200,nullptr,nullptr};
        s.resize(SendMessageW(text,EM_GETTEXTEX,WPARAM(&g),LPARAM(s.data())));return s;
    }
    CHARRANGE selection()const{CHARRANGE r{};SendMessageW(text,EM_EXGETSEL,0,LPARAM(&r));return r;}
    void select(LONG a,LONG b){CHARRANGE r{a,b};SendMessageW(text,EM_EXSETSEL,0,LPARAM(&r));}
    static int paragraph(const wstring& s,int p){return p>0?int(s.rfind(L'\r',p-1)+1):0;}
    static int paragraphEnd(const wstring& s,int p){auto n=s.find(L'\r',p);return n==wstring::npos?int(s.size()):int(n);}
    static wchar_t marker(const wstring& s,int p){
        return p+3<=int(s.size())&&(s[p]==L'☐'||s[p]==L'☑'||s[p]==L'•')&&s[p+1]==L' '&&s[p+2]==L' '?s[p]:0;
    }
    // Text typed next to a check box or over it must not take its size and colour.
    void plain(){
        auto r=selection();int from=max(0,int(r.cpMin)-1);
        wchar_t buf[4]{};TEXTRANGEW range{{from,r.cpMin+1},buf};SendMessageW(text,EM_GETTEXTRANGE,0,LPARAM(&range));
        if(wcspbrk(buf,L"☐☑"))format(CFM_COLOR|CFM_SIZE,0);
    }
    void put(int from,int to,const wstring& s){select(from,to);plain();SendMessageW(text,EM_REPLACESEL,TRUE,LPARAM(s.c_str()));}
    void format(DWORD mask,DWORD effects,LONG height=240,WPARAM scope=SCF_SELECTION){
        CHARFORMAT2W f{};f.cbSize=sizeof(f);f.dwMask=mask;f.dwEffects=effects;f.yHeight=height;
        f.crTextColor=dark?RGB(247,247,248):RGB(40,40,41);wcscpy(f.szFaceName,L"Segoe UI");
        SendMessageW(text,EM_SETCHARFORMAT,scope,LPARAM(&f));
    }
    static constexpr DWORD styles=CFM_BOLD|CFM_ITALIC|CFM_UNDERLINE|CFM_STRIKEOUT;
    void recolor(){
        bool was=binding;binding=true;
        SendMessageW(text,EM_SETBKGNDCOLOR,0,dark?RGB(34,34,36):RGB(255,255,255));
        format(CFM_FACE|CFM_SIZE|CFM_COLOR|styles,0,240,SCF_DEFAULT);
        format(CFM_COLOR,0,0,SCF_ALL);
        auto s=raw();
        if(s.find_first_of(L"☐☑")!=wstring::npos){
            auto r=selection();SendMessageW(text,WM_SETREDRAW,FALSE,0);
            for(int p=0;p<int(s.size());p=paragraphEnd(s,p)+1)if(wchar_t m=marker(s,p);m&&m!=L'•')tint(p);
            select(r.cpMin,r.cpMax);SendMessageW(text,WM_SETREDRAW,TRUE,0);InvalidateRect(text,nullptr,FALSE);
        }
        binding=was;
    }
    static DWORD CALLBACK writer(DWORD_PTR out,LPBYTE data,LONG n,LONG* done){
        ((string*)out)->append((const char*)data,n);*done=n;return 0;
    }
    static DWORD CALLBACK reader(DWORD_PTR in,LPBYTE data,LONG n,LONG* done){
        auto& s=*(string_view*)in;
        *done=LONG(min<size_t>(n,s.size()));memcpy(data,s.data(),*done);s.remove_prefix(*done);return 0;
    }
    // Copy the formatting back into the note that is open in the editor.
    void flush(){
        if(stale&&editing>=0&&editing<int(book.items.size())){
            string out;EDITSTREAM io{DWORD_PTR(&out),0,writer};
            SendMessageW(text,EM_STREAMOUT,SF_RTF,LPARAM(&io));
            book.items[editing].rich=io.dwError?string():move(out);
        }
        stale=false;
    }
    void open(const Entry* e){
        editing=book.current;
        SendMessageW(text,EM_SETREADONLY,FALSE,0);
        bool ok=false;
        if(e&&!e->rich.empty()){
            string_view data=e->rich;EDITSTREAM io{DWORD_PTR(&data),0,reader};
            SendMessageW(text,EM_STREAMIN,SF_RTF,LPARAM(&io));
            // Reading RTF back may add one closing paragraph.
            if(read(text)==e->body+L"\r\n"){int n=int(raw().size());put(n-1,n,L"");}
            ok=!io.dwError&&read(text)==e->body;
        }
        if(!ok){SetWindowTextW(text,L"");recolor();SetWindowTextW(text,e?e->body.c_str():L"");}
        recolor();select(0,0);
        SendMessageW(text,EM_EMPTYUNDOBUFFER,0,0);
        SendMessageW(text,EM_SETREADONLY,!e||e->trash,0);
    }
    void touch(){
        if(auto e=book.selected()){stale=true;e->changed=time(nullptr);mark();}
    }
    void toggleStyle(DWORD bit){
        CHARFORMAT2W f{};f.cbSize=sizeof(f);
        SendMessageW(text,EM_GETCHARFORMAT,SCF_SELECTION,LPARAM(&f));
        format(bit,(f.dwMask&bit)&&(f.dwEffects&bit)?0:bit);touch();
    }
    void paragraphStyle(bool title){
        auto s=raw();auto r=selection();
        select(paragraph(s,r.cpMin),paragraphEnd(s,max(r.cpMin,r.cpMax-1)));
        format(styles|CFM_SIZE,title?CFE_BOLD:0,title?330:240);
        select(r.cpMin,r.cpMax);touch();
    }
    // A check box is larger than the text and golden, so it reads as a button.
    void tint(int p){
        select(p,p+1);
        CHARFORMAT2W f{};f.cbSize=sizeof(f);f.dwMask=CFM_COLOR|CFM_SIZE;f.yHeight=300;
        f.crTextColor=dark?RGB(255,196,61):RGB(196,128,0);
        SendMessageW(text,EM_SETCHARFORMAT,SCF_SELECTION,LPARAM(&f));
    }
    // Replace the marker of the paragraph at p. Zero removes it.
    void setMarker(int p,wchar_t value){
        auto s=raw();wchar_t old=marker(s,p);
        if(old==value)return;
        put(p,p+(old?3:0),value?wstring(1,value)+L"  ":L"");
        s=raw();select(p+(value?3:0),paragraphEnd(s,p));
        if(value==L'☑'||old==L'☑')format(CFM_STRIKEOUT,value==L'☑'?CFE_STRIKEOUT:0);
        if(value){select(p,p+3);format(CFM_STRIKEOUT|CFM_COLOR|CFM_SIZE,0);}
        if(value&&value!=L'•')tint(p);
    }
    RECT lit{}; // the check box under the pointer
    // The start of the paragraph whose check box is at pt, or -1. Reads four characters, not the whole note.
    int markerAt(POINT pt,RECT* area=nullptr)const{
        auto e=book.items.empty()||book.current<0||book.current>=int(book.items.size())?nullptr:&book.items[book.current];
        if(!e||e->trash)return -1;
        POINTL at{pt.x,pt.y},top{},next{},end{};
        int cp=int(SendMessageW(text,EM_CHARFROMPOS,0,LPARAM(&at)));
        int p=int(SendMessageW(text,EM_LINEINDEX,SendMessageW(text,EM_EXLINEFROMCHAR,0,cp),0));
        int from=max(0,p-1);
        wchar_t buf[8]{};TEXTRANGEW range{{from,p+3},buf};SendMessageW(text,EM_GETTEXTRANGE,0,LPARAM(&range));
        wstring s=buf;int i=p-from;
        if(p<0||(i&&s[0]!=L'\r'))return -1;
        wchar_t m=marker(s,i);
        if(cp>p+2||(m!=L'☐'&&m!=L'☑'))return -1;
        SendMessageW(text,EM_POSFROMCHAR,WPARAM(&top),p);SendMessageW(text,EM_POSFROMCHAR,WPARAM(&next),p+1);
        SendMessageW(text,EM_POSFROMCHAR,WPARAM(&end),p+2);
        if(pt.x>end.x||pt.y<top.y||pt.y>top.y+lround(28*k))return -1;
        if(area)*area={top.x-lround(3*k),top.y,next.x+lround(3*k),top.y+lround(27*k)};
        return p;
    }
    void light(POINT pt){
        RECT r{};markerAt(pt,&r);
        if(EqualRect(&r,&lit))return;
        for(auto* old:{&lit,&r})InvalidateRect(text,old,FALSE);
        lit=r;
    }
    bool clickMarker(POINT pt){
        int p=markerAt(pt);if(p<0)return false;
        auto s=raw();auto r=selection();
        setMarker(p,marker(s,p)==L'☐'?L'☑':L'☐');select(r.cpMin,r.cpMax);touch();return true;
    }
    // Enter continues a list, Enter on an empty item or Backspace after a marker ends it.
    bool listKey(WPARAM key){
        auto e=book.selected();if(!e||e->trash||GetKeyState(VK_SHIFT)<0)return false;
        auto s=raw();auto r=selection();int p=paragraph(s,r.cpMin);wchar_t m=marker(s,p);
        if(!m||r.cpMin<p+3)return false;
        if(key==VK_BACK){
            if(r.cpMin!=r.cpMax||r.cpMin!=p+3)return false;
            setMarker(p,0);select(p,p);return true;
        }
        if(paragraphEnd(s,p)==p+3){setMarker(p,0);select(p,p);return true;}
        put(r.cpMin,r.cpMax,wstring(L"\r")+(m==L'•'?m:L'☐')+L"  ");
        int next=r.cpMin+1;
        if(m!=L'•')tint(next);
        if(m==L'☑'){select(next,paragraphEnd(raw(),next));format(CFM_STRIKEOUT,0);}
        select(next+3,next+3);format(CFM_STRIKEOUT,0);return true;
    }
    static inline WNDPROC richProc=nullptr;
    static LRESULT CALLBACK textProc(HWND h,UINT msg,WPARAM a,LPARAM b){
        auto self=(Window*)GetWindowLongPtrW(GetParent(h),GWLP_USERDATA);
        if(self&&msg==WM_LBUTTONDOWN&&self->clickMarker({GET_X_LPARAM(b),GET_Y_LPARAM(b)})){SetFocus(h);return 0;}
        if(self&&msg==WM_RBUTTONUP){self->contextMenu(-1);return 0;}
        if(self&&msg==WM_CHAR&&a>=32)self->plain();
        if(self&&msg==WM_SETCURSOR&&LOWORD(b)==HTCLIENT){
            DWORD at=GetMessagePos();POINT p{GET_X_LPARAM(at),GET_Y_LPARAM(at)};ScreenToClient(h,&p);
            if(self->markerAt(p)>=0){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}
        }
        if(self&&(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE)){
            self->light(msg==WM_MOUSELEAVE?POINT{-1000,-1000}:POINT{GET_X_LPARAM(b),GET_Y_LPARAM(b)});
            if(msg==WM_MOUSEMOVE){TRACKMOUSEEVENT watch{sizeof(watch),TME_LEAVE,h,0};TrackMouseEvent(&watch);}
            if(!IsRectEmpty(&self->lit)&&!(a&MK_LBUTTON))return 0;
        }
        auto result=CallWindowProcW(richProc,h,msg,a,b);
        if(self&&msg==WM_PAINT&&!IsRectEmpty(&self->lit)){
            HDC dc=GetDC(h);auto& r=self->lit;
            auto pen=CreatePen(PS_SOLID,max(1,int(lround(1.6f*self->k))),self->dark?RGB(255,196,61):RGB(196,128,0));
            auto oldPen=SelectObject(dc,pen),oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
            int round=lround(9*self->k);RoundRect(dc,r.left,r.top,r.right,r.bottom,round,round);
            SelectObject(dc,oldPen);SelectObject(dc,oldBrush);DeleteObject(pen);ReleaseDC(h,dc);
        }
        return result;
    }
    // The one-line fields show the same menu as the text of a note.
    static inline WNDPROC lineProc=nullptr;
    static LRESULT CALLBACK fieldProc(HWND h,UINT msg,WPARAM a,LPARAM b){
        if(msg==WM_CONTEXTMENU)return 0;
        if(msg==WM_RBUTTONUP){
            SetFocus(h);
            if(auto self=(Window*)GetWindowLongPtrW(GetParent(h),GWLP_USERDATA))self->contextMenu(-1);
            return 0;
        }
        return CallWindowProcW(lineProc,h,msg,a,b);
    }
    void fill(HMENU m,bool style,int base){
        auto e=book.selected();
        bool line=!style&&lastEdit&&(lastEdit==findBox||lastEdit==folderInput);
        UINT state=line||(e&&!e->trash)?0:MF_GRAYED;
        auto add=[&](int id,const wchar_t* title,wchar_t glyph,UINT flags){menu::add(m,base+id,title,glyph,flags);};
        if(style){
            add(40,ru(L"Жирный\tCtrl+B"),0xe8dd,state);add(41,ru(L"Курсив\tCtrl+I"),0xe8db,state);
            add(42,ru(L"Подчёркнутый\tCtrl+U"),0xe8dc,state);add(43,ru(L"Зачёркнутый"),0xede0,state);
            AppendMenuW(m,MF_SEPARATOR,0,nullptr);
            add(44,ru(L"Заголовок"),0xe8e8,state);add(45,ru(L"Основной текст"),0xe8e7,state);
            AppendMenuW(m,MF_SEPARATOR,0,nullptr);
            add(23,ru(L"Маркированный список"),0xe8fd,state);add(24,ru(L"Чек-лист"),0xe9d5,state);
        }else{
            add(50,ru(L"Отменить\tCtrl+Z"),0xe7a7,state);add(51,ru(L"Повторить\tCtrl+Y"),0xe7a6,state);
            AppendMenuW(m,MF_SEPARATOR,0,nullptr);
            add(52,ru(L"Вырезать\tCtrl+X"),0xe8c6,state);add(53,ru(L"Копировать\tCtrl+C"),0xe8c8,0);
            add(54,ru(L"Вставить\tCtrl+V"),0xe77f,state);add(55,ru(L"Выделить всё\tCtrl+A"),0xe8b3,0);
        }
    }
    // -1: text, 10000: format, otherwise a hit id of a folder, the trash or a note.
    void contextMenu(int id){
        HMENU m=CreatePopupMenu();
        auto add=[&](int cmd,const wchar_t* title,wchar_t glyph){menu::add(m,cmd,title,glyph);};
        if(id==-1||id==10000)fill(m,id==10000,0);
        else if(id==11)add(62,ru(L"Очистить корзину…"),0xe74d);
        else if(id>=100&&id<200){add(60,ru(L"Переименовать…"),0xe8ac);if(id>100)add(61,ru(L"Удалить папку…"),0xe74d);}
        else if(auto e=book.selected()){
            if(!e->trash){add(22,e->pinned?ru(L"Открепить"):ru(L"Закрепить"),e->pinned?0xe77a:0xe718);add(25,ru(L"Переместить в папку…"),0xe8de);}
            add(26,ru(L"Экспорт…"),0xede1);add(21,e->trash?ru(L"Восстановить"):ru(L"Удалить в корзину"),e->trash?0xe7a7:0xe74d);
            if(e->trash)add(63,ru(L"Удалить навсегда…"),0xe74d);
        }
        POINT p{};GetCursorPos(&p);
        if(id==10000){p={lround((split+243)*k),lround(49*k)};ClientToScreen(w,&p);}
        int cmd=menu::track(m,p.x,p.y);
        DestroyMenu(m);
        if(cmd)action(cmd);
    }
    bool sure(const wchar_t* title,const wchar_t* text,const wchar_t* yes=ru(L"Удалить"),wchar_t glyph=0xe74d){
        return menu::ask(w,title,text,{yes,ru(L"Отмена")},glyph,true)==1;
    }
    static void put(HWND h,const wstring& value){
        SetWindowTextW(h,value.c_str());SendMessageW(h,EM_SETMODIFY,FALSE,0);
    }
    void sync(){
        flush();
        binding=true;
        auto e=book.selected();
        put(heading,e?e->title:L"");open(e);
        SendMessageW(heading,EM_SETREADONLY,e&&e->trash,0);
        for(auto h:{heading,text})ShowWindow(h,e?SW_SHOWNA:SW_HIDE);
        if(read(findBox)!=book.query)put(findBox,book.query);
        ShowWindow(folderInput,adding?SW_SHOWNA:SW_HIDE);
        binding=false;
        redraw();
    }
    void mark(){
        book.dirty=true;SetTimer(w,1,470,nullptr);redraw();
    }
    bool save(){
        if(w){KillTimer(w,1);flush();}
        bool ok=book.save();redraw();return ok;
    }
    void create(){
        if(book.items.size()>=10000){warn(ru(L"Достигнут предел заметок."));return;}
        book.add();
        auto rows=book.visible();
        book.scroll=int(std::find(rows.begin(),rows.end(),book.current)-rows.begin());
        adding=false;sync();SetFocus(heading);mark();
    }
    void submitFolder(){
        auto name=read(folderInput);
        size_t start=name.find_first_not_of(L" \t");
        if(start==wstring::npos)return;
        name=name.substr(start,name.find_last_not_of(L" \t")-start+1);
        if(renaming>=0?!book.rename(renaming,name):!book.folder(name)){
            warn(ru(L"Выберите другое название. Можно создать до 64 папок."));return;
        }
        if(renaming<0)railScroll=int(book.folders.size());
        adding=false;renaming=-1;sync();mark();SetFocus(w);
    }
    void exportFile(){
        wchar_t file[MAX_PATH]{};wcscpy(file,ru(L"Заметка"));
        OPENFILENAMEW of{sizeof(of)};
        of.hwndOwner=w;of.lpstrFile=file;of.nMaxFile=MAX_PATH;
        auto kinds=fileKinds({ru(L"Текст (*.txt)"),L"*.txt",L"Markdown (*.md)",L"*.md"});of.lpstrFilter=kinds.c_str();
        of.nFilterIndex=1;of.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
        of.lpstrDefExt=nullptr;
        if(!GetSaveFileNameW(&of))return;
        wstring dest=file;
        auto ext=fs::path(file).extension().wstring();
        if(ext.empty()){
            ext=of.nFilterIndex==2?L".md":L".txt";dest+=ext;
            if(exists(dest)&&!sure(ru(L"Заменить файл?"),ru(L"Файл с таким именем уже есть."),ru(L"Заменить"),0xe8a5))return;
        }
        bool md=!_wcsicmp(ext.c_str(),L".md");
        if(!md&&_wcsicmp(ext.c_str(),L".txt")){warn(ru(L"Выберите файл .txt или .md."));return;}
        if(!book.exportTo(dest,md))warn(ru(L"Не удалось экспортировать заметку."));
    }
    void moveEntry(){
        HMENU m=CreatePopupMenu();
        auto e=book.selected();
        for(size_t j=0;j<book.folders.size();j++)
            menu::add(m,int(j)+1,book.folders[j].c_str(),0xe8b7,j==e->folder?MF_CHECKED:0);
        POINT p{LONG((split+200)*k),LONG(49*k)};ClientToScreen(w,&p);
        int id=menu::track(m,p.x,p.y);
        DestroyMenu(m);
        if(id>0&&id<=int(book.folders.size())){
            e->folder=id-1;book.group=id-1;book.query.clear();book.tag.clear();
            book.scroll=0;railScroll=id-1;sync();mark();
        }
    }
    void listItem(bool check){
        auto e=book.selected();if(!e||e->trash)return;
        auto s=raw();auto r=selection();
        int start=paragraph(s,r.cpMin),p=paragraph(s,max(r.cpMin,r.cpMax-1));
        wchar_t old=marker(s,start);
        wchar_t next=check?(old==L'☐'?L'☑':L'☐'):old==L'•'?0:L'•';
        // From the last paragraph back, so earlier positions stay valid.
        for(;;p=paragraph(s,p-1)){setMarker(p,next);if(p<=start)break;}
        SetFocus(text);
        int caret=max(start+(next?3:0),int(r.cpMin)+(next?3:0)-(old?3:0));
        if(r.cpMin==r.cpMax)select(caret,caret);
        touch();
    }
    void action(int id){
        auto e=book.selected();
        if(id==1){SendMessageW(w,WM_CLOSE,0,0);return;}
        if(id==2){ShowWindow(w,SW_MINIMIZE);return;}
        if(id==3){ShowWindow(w,IsZoomed(w)?SW_RESTORE:SW_MAXIMIZE);return;}
        if(id==60||id==61){
            int folder=book.group;
            if(folder<0||folder>=int(book.folders.size()))return;
            if(id==60){
                adding=true;renaming=folder;sync();
                put(folderInput,book.folders[folder]);SetFocus(folderInput);SendMessageW(folderInput,EM_SETSEL,0,-1);
            }else if(folder&&sure(ru(L"Удалить папку?"),ru(L"Заметки из неё переместятся в первую папку."))){
                flush();book.removeFolder(folder);railScroll=0;sync();mark();
            }
            return;
        }
        if(id==62||id==63){
            if(id==62?!sure(ru(L"Очистить корзину?"),ru(L"Все заметки из неё удалятся навсегда. Отменить это нельзя.")):
                !e||!e->trash||!sure(ru(L"Удалить заметку навсегда?"),ru(L"Отменить это нельзя.")))return;
            flush();editing=-1;
            if(id==62)book.emptyTrash();else book.erase(book.current);
            sync();mark();return;
        }
        if(id>=50&&id<=55){
            HWND h=lastEdit&&IsWindowVisible(lastEdit)?lastEdit:text;SetFocus(h);
            const UINT cmds[]={EM_UNDO,EM_REDO,WM_CUT,WM_COPY,WM_PASTE};
            if(id==55)SendMessageW(h,EM_SETSEL,0,-1);
            else if(id==54&&h==text){plain();SendMessageW(h,EM_PASTESPECIAL,CF_UNICODETEXT,0);}
            else SendMessageW(h,cmds[id-50],0,0);
            return;
        }
        if(id==12){adding=true;renaming=-1;put(folderInput,L"");sync();SetFocus(folderInput);return;}
        if(id==13){submitFolder();return;}
        if(id==20){create();return;}
        if(id==27){SetFocus(findBox);SendMessageW(findBox,EM_SETSEL,0,-1);return;}
        if(id==10||id==11||(id>=100&&id<100+int(book.folders.size()))||
           (id>=200&&id<1000&&id<200+int(tags.size()))){
            adding=false;renaming=-1;
            book.group=id==11?-2:id<100||id>=200?-1:id-100;
            book.tag=id>=200?tags[id-200]:L"";
            book.query.clear();book.choose();sync();return;
        }
        if(id>=1000&&id-1000<int(book.items.size())){
            book.current=id-1000;adding=false;sync();SetFocus(text);return;
        }
        if(!e)return;
        if(id==21){book.toggleTrash();sync();mark();return;}
        if(id==26){exportFile();return;}
        if(e->trash)return;
        if(id==22){e->pinned=!e->pinned;book.scroll=0;mark();}
        if(id==23||id==24)listItem(id==24);
        if(id==28)contextMenu(10000);
        if(id>=40&&id<=43){const DWORD bits[]={CFM_BOLD,CFM_ITALIC,CFM_UNDERLINE,CFM_STRIKEOUT};toggleStyle(bits[id-40]);}
        if(id==44||id==45)paragraphStyle(id==44);
        if(id>=40&&id<=45)SetFocus(text);
        if(id==25)moveEntry();
    }
    bool keys(const MSG& msg){
        if(!w||msg.message!=WM_KEYDOWN||(msg.hwnd!=w&&!IsChild(w,msg.hwnd)))return false;
        bool ctrl=GetKeyState(VK_CONTROL)<0;
        auto key=msg.wParam;
        if(ctrl&&key=='N')create();
        else if(ctrl&&key=='S')save();
        else if(ctrl&&key=='F')action(27);
        else if(ctrl&&key=='A'&&msg.hwnd!=w)SendMessageW(msg.hwnd,EM_SETSEL,0,-1);
        else if(ctrl&&key=='W')action(1);
        else if(ctrl&&msg.hwnd==text&&(key=='B'||key=='I'||key=='U'))action(key=='B'?40:key=='I'?41:42);
        else if(msg.hwnd==text&&((ctrl&&key=='V')||(key==VK_INSERT&&GetKeyState(VK_SHIFT)<0)))action(54);
        else if(msg.hwnd==text&&!ctrl&&(key==VK_RETURN||key==VK_BACK))return listKey(key);
        else if(key==VK_RETURN&&msg.hwnd==heading)SetFocus(text);
        else if(key==VK_RETURN&&msg.hwnd==folderInput)submitFolder();
        else if(key==VK_RETURN&&msg.hwnd==findBox&&book.selected())SetFocus(text);
        else if(key==VK_ESCAPE){
            if(adding){adding=false;renaming=-1;ShowWindow(folderInput,SW_HIDE);redraw();}
            else if(!book.query.empty())put(findBox,L"");
            else {action(1);return true;}
            SetFocus(w);
        }else if(key==VK_TAB){
            SetFocus(msg.hwnd==heading&&book.selected()?text:msg.hwnd==findBox&&book.selected()?heading:findBox);
        }else return false;
        return true;
    }
    void controls(){
        binding=true;
        auto edit=[&](int id,DWORD extra,int maxChars,const wchar_t* cue,const wchar_t* type=L"EDIT"){
            HWND child=CreateWindowExW(0,type,L"",WS_CHILD|WS_VISIBLE|extra,0,0,1,1,w,
                       HMENU(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
            SendMessageW(child,EM_SETLIMITTEXT,maxChars,0);
            SendMessageW(child,0x1501,TRUE,(LPARAM)cue);
            return child;
        };
        heading=edit(1,ES_AUTOHSCROLL,240,ru(L"Заголовок"));
        static HMODULE lib=LoadLibraryExW(L"Msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        text=lib?edit(2,ES_MULTILINE|ES_WANTRETURN|ES_AUTOVSCROLL,900000,L"",MSFTEDIT_CLASS):nullptr;
        if(text){
            SendMessageW(text,EM_EXLIMITTEXT,0,900000);
            SendMessageW(text,EM_SETEVENTMASK,0,ENM_CHANGE);
            richProc=(WNDPROC)SetWindowLongPtrW(text,GWLP_WNDPROC,LONG_PTR(textProc));
        }
        findBox=edit(3,ES_AUTOHSCROLL,100,ru(L"Поиск"));
        folderInput=edit(4,ES_AUTOHSCROLL,60,ru(L"Название папки"));
        for(auto h:{heading,findBox,folderInput})if(h)lineProc=(WNDPROC)SetWindowLongPtrW(h,GWLP_WNDPROC,LONG_PTR(fieldProc));
        binding=false;
    }
    void changed(HWND child){
        if(binding)return;
        if(child==text&&!IsRectEmpty(&lit)){InvalidateRect(text,&lit,FALSE);lit={};}
        if(child==findBox){book.query=read(findBox);book.choose();sync();return;}
        auto e=book.selected();if(!e||e->trash)return;
        if(child==heading)e->title=read(child);
        else if(child==text){e->body=read(child);stale=true;}
        else return;
        e->changed=time(nullptr);mark();
    }
    void layoutControls(){
        auto place=[&](HWND child,Box box){
            int x=lround(box.x*k),y=lround(box.y*k),a=lround(box.w*k),b=lround(box.h*k);
            RECT r{};GetWindowRect(child,&r);MapWindowPoints(nullptr,w,reinterpret_cast<POINT*>(&r),2);
            if(r.left!=x||r.top!=y||r.right-r.left!=a||r.bottom-r.top!=b)
                SetWindowPos(child,nullptr,x,y,a,b,SWP_NOZORDER|SWP_NOACTIVATE);
        };
        place(heading,title);place(text,body);place(findBox,search);place(folderInput,newFolder);
    }
    void theme(float next){
        if(k==next&&normal&&dark==prefs.dark)return;
        dark=prefs.dark;k=next;
        if(paper)DeleteObject(paper);
        if(field)DeleteObject(field);
        paper=CreateSolidBrush(dark?RGB(34,34,36):RGB(255,255,255));
        field=CreateSolidBrush(dark?RGB(59,59,64):RGB(236,238,240));
        auto make=[&](int size,int weight){
            return CreateFontW(-lround(k*size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        };
        auto f1=make(16,400),f2=make(26,650),f3=make(14,400);
        recolor();
        if(int dpi=GetDpiForWindow(w))SendMessageW(text,EM_SETZOOM,lround(k*96),dpi==lround(k*96)?lround(k*96):dpi);
        for(auto child:{heading,findBox,folderInput}){
            SendMessageW(child,WM_SETFONT,(WPARAM)(child==heading?f2:f3),TRUE);
            SendMessageW(child,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
        }
        for(auto f:{normal,large,small})if(f)DeleteObject(f);
        normal=f1;large=f2;small=f3;
    }
    void release(){
        for(auto f:{normal,large,small})if(f)DeleteObject(f);
        if(paper)DeleteObject(paper);
        if(field)DeleteObject(field);
        *this=Window{};
    }
    LRESULT event(UINT msg,WPARAM a,LPARAM b){
        auto hitPoint=[&](LPARAM p){return hit(GET_X_LPARAM(p)/k,GET_Y_LPARAM(p)/k);};
        switch(msg){
        case WM_NCCALCSIZE:
            if(a&&IsZoomed(w)){
                auto& r=((NCCALCSIZE_PARAMS*)b)->rgrc[0];
                MONITORINFO info{sizeof(info)};
                if(GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&info))r=info.rcWork;
            }
            return 0;
        case WM_NCHITTEST:{
            POINT pt{GET_X_LPARAM(b),GET_Y_LPARAM(b)};ScreenToClient(w,&pt);
            RECT r{};GetClientRect(w,&r);
            if(!IsZoomed(w)){
                int gap=max(4,int(k*5));
                bool l=pt.x<gap,t=pt.y<gap,rt=pt.x>=r.right-gap,bt=pt.y>=r.bottom-gap;
                if(t)return l?HTTOPLEFT:rt?HTTOPRIGHT:HTTOP;
                if(bt)return l?HTBOTTOMLEFT:rt?HTBOTTOMRIGHT:HTBOTTOM;
                if(l)return HTLEFT;
                if(rt)return HTRIGHT;
            }
            return pt.y<56*k&&hit(pt.x/k,pt.y/k)<0?HTCAPTION:HTCLIENT;}
        case WM_GETMINMAXINFO:{
            float scale=GetDpiForWindow(w)/96.f;
            ((MINMAXINFO*)b)->ptMinTrackSize={min(LONG(875*scale),LONG(GetSystemMetrics(SM_CXSCREEN))),
              min(LONG(524*scale),LONG(GetSystemMetrics(SM_CYSCREEN)-60))};return 0;}
        case WM_DPICHANGED:{
            auto r=(RECT*)b;SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER);
            redraw();return 0;}
        case WM_TIMER:if(a==1)save();else if(a==2)animate();return 0;
        case WM_ERASEBKGND:return 1;
        case WM_CLOSE:
            if(!save()){warn(ru(L"Запись не удалась. Скопируйте текст или повторите сохранение с помощью Ctrl+S."));return 0;}
            DestroyWindow(w);return 0;
        case WM_QUERYENDSESSION:save();return TRUE;
        case WM_DESTROY:save();return 0;
        case WM_COMMAND:
            if(HIWORD(a)==EN_CHANGE)changed((HWND)b);
            if(HIWORD(a)==EN_SETFOCUS)lastEdit=(HWND)b;
            if(HIWORD(a)==EN_MAXTEXT&&!binding)MessageBeep(MB_ICONEXCLAMATION);
            return 0;
        case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:{
            HDC dc=HDC(a);bool searchBox=HWND(b)==findBox;
            SetTextColor(dc,dark?RGB(247,247,248):RGB(40,40,41));
            SetBkColor(dc,searchBox?(dark?RGB(59,59,64):RGB(236,238,240)):(dark?RGB(34,34,36):RGB(255,255,255)));
            return LRESULT(searchBox?field:paper);}
        case WM_SIZE:
            if(a==SIZE_MINIMIZED)image.reset();
            else redraw();
            return 0;
        case WM_PAINT:{
            PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);
            RECT r{};GetClientRect(w,&r);
            if(r.right>1&&r.bottom>1&&!IsIconic(w)&&heading){
                theme(min({GetDpiForWindow(w)/96.f,r.right/875.f,r.bottom/524.f}));
                if(!image||image->width!=r.right||image->height!=r.bottom)image=make_unique<Canvas>(r.right,r.bottom);
                auto& c=*image;c.begin();
                {Transform tr(c,at(0,0,k));paint(c,r.right/k,r.bottom/k);}
                if(c.end()){
                    layoutControls();
                    BitBlt(dc,0,0,r.right,r.bottom,c.dc,0,0,SRCCOPY);
                }
            }
            EndPaint(w,&ps);return 0;}
        case WM_MOUSEWHEEL:{
            POINT p{GET_X_LPARAM(b),GET_Y_LPARAM(b)};ScreenToClient(w,&p);
            delta+=GET_WHEEL_DELTA_WPARAM(a);
            int steps=delta/WHEEL_DELTA;delta%=WHEEL_DELTA;
            if(p.x<rail*k)railScroll=clamp(railScroll-steps,0,railMax);
            else if(p.x<split*k)book.scroll=clamp(book.scroll-steps,0,scrollMax);
            else return DefWindowProcW(w,msg,a,b);
            redraw();return 0;}
        case WM_MOUSEMOVE:{
            int id=hitPoint(b);
            if(hot!=id){hot=id;redraw();}
            if(id>=0)SetCursor(LoadCursorW(nullptr,IDC_HAND));
            TRACKMOUSEEVENT watch{sizeof(watch),TME_LEAVE,w,0};TrackMouseEvent(&watch);return 0;}
        case WM_MOUSELEAVE:hot=-1;redraw();return 0;
        case WM_LBUTTONDOWN:action(hitPoint(b));return 0;
        case WM_RBUTTONUP:{
            int id=hitPoint(b);
            if(id==11||id>=1000||(id>=100&&id<200)){
                if(id>=1000||book.group!=(id==11?-2:id-100))action(id);
                contextMenu(id);
            }
            return 0;}
        }
        return DefWindowProcW(w,msg,a,b);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM a,LPARAM b){
        if(msg==WM_NCCREATE){
            auto obj=(Window*)((CREATESTRUCTW*)b)->lpCreateParams;
            obj->w=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(obj));
        }
        auto obj=(Window*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
        if(!obj)return DefWindowProcW(hwnd,msg,a,b);
        auto result=obj->event(msg,a,b);
        if(msg==WM_NCDESTROY){SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);obj->release();}
        return result;
    }
    void show(){
        if(w){ShowWindow(w,IsIconic(w)?SW_RESTORE:SW_SHOW);SetForegroundWindow(w);return;}
        if(!book.load()){
            warn(ru(L"Не удалось прочитать заметки. Файл оставлен без изменений. Копии находятся в папке MacDesktop\\Notes в LocalAppData."));return;
        }
        WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpszClassName=L"MacDesktop.Notes";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(10));wc.style=CS_DBLCLKS;
        RegisterClassW(&wc);
        RECT desktop{};SystemParametersInfoW(SPI_GETWORKAREA,0,&desktop,0);
        int sw=desktop.right-desktop.left,sh=desktop.bottom-desktop.top;
        float scale=min({GetDpiForSystem()/96.f,sw/1180.f,sh/770.f});
        int width=lround(1160*scale),height=lround(714*scale);
        auto hwnd=CreateWindowExW(0,wc.lpszClassName,ru(L"Заметки — MacDesktop"),
            WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,desktop.left+(sw-width)/2,desktop.top+(sh-height)/2,
            width,height,nullptr,nullptr,wc.hInstance,this);
        if(!hwnd){warn(ru(L"Не удалось открыть заметки."));return;}
        controls();
        if(!heading||!text||!findBox||!folderInput){DestroyWindow(w);warn(ru(L"Не удалось создать редактор."));return;}
        int round=2;DwmSetWindowAttribute(w,33,&round,sizeof(round));
        darkTitle(w,prefs.dark);
        theme(scale);sync();
        if(motion::options.panels&&SetTimer(w,2,12,nullptr)){
            SetWindowLongPtrW(w,GWL_EXSTYLE,GetWindowLongPtrW(w,GWL_EXSTYLE)|WS_EX_LAYERED);
            appear.play(motion::now(),0,1,265);animate();
        }
        ShowWindow(w,SW_SHOW);UpdateWindow(w);SetForegroundWindow(w);
        SetFocus(book.selected()?text:findBox);
    }
};
static Window window;
}
