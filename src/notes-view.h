#pragma once
#include "notebook.h"

namespace notes {
struct View {
    Book book;
    static constexpr float rail=211,split=498;
    int hot=-1,railScroll=0,railMax=0,scrollMax=0;
    bool adding=false;
    int renaming=-1;
    vector<pair<Box,int>> areas;
    vector<wstring> tags;
    Box title,body,search,newFolder;
    int hit(float x,float y)const{
        for(auto it=areas.rbegin();it!=areas.rend();++it)if(it->first.has(x,y))return it->second;
        return -1;
    }
    void paint(Canvas& c,float w,float h,bool sample=false){
        bool dark=prefs.dark;
        Color fg=dark?0xf7f7f8:0x282829,sub=dark?0xb8b8be:0x717176;
        Color paper=dark?0x222224:white,edge=dark?0x444448:0xe3e3e3;
        Color yellow=dark?0xffcd47:0xbc8200,active=dark?0x6d5224:0xffe69a;
        float right=w-split;
        areas.clear();
        auto zone=[&](Box b,int id,bool hover=true){
            areas.emplace_back(b,id);
            if(hover&&id==hot)c.box(b,7,fg,.085f);
        };
        auto tool=[&](float x,int id,wchar_t glyph,bool enabled=true,Color color=0){
            Box b{x,10,36,36};
            if(enabled)zone(b,id);
            c.sym(glyph,b,18,color?color:sub,enabled?1.f:.32f);
        };
        c.box({0,0,w,h},0,paper);
        c.grad({0,0,rail,h},0,dark?0x393940:0xe8eff3,dark?0x232329:0xf1eee7,1,1,true);
        c.glow(0,0,196,268,0x89c8db,dark?.08f:.22f);
        c.box({rail,0,split-rail,h},0,dark?0x29292c:0xfafbfc);
        c.box({rail,0,w-rail,56},0,dark?0x303033:0xf8f8f9);
        c.line(rail,56,w,56,1,edge);
        for(float x:{rail,split})c.line(x,0,x,h,1,dark?0x47474b:0xd9d9dc);
        const Color dots[]={0xff5e57,0xffbd2e,0x29c840};
        const wchar_t signs[]={0xe8bb,0xe921,0xe922};
        for(int j=0;j<3;j++){
            float x=24+j*21;Box b{x-9,19,18,18};zone(b,1+j,false);
            c.dot(x,28,6.8,dots[j]);c.dot(x,28,6.6,0,.1f,.8);
            if(hot>=1&&hot<=3)c.sym(signs[j],b,8,0x302821);
        }
        c.text(ru(L"Заметки"),{88,8,115,40},16,fg,650);
        c.text(ru(L"На этом ПК"),{19,62,172,27},13,sub,550);
        auto selected=book.selected();
        bool editing=selected&&!selected->trash;
        int live=0,removed=0;
        vector<int> count(book.folders.size());
        set<wstring> chips;
        for(auto& e:book.items){
            if(e.trash){++removed;continue;}
            ++count[e.folder];++live;auto tt=e.tags();chips.insert(tt.begin(),tt.end());
        }
        tags.assign(chips.begin(),chips.end());
        int capacity=max(2,int((h-310)/35));
        railMax=max(0,int(count.size())-capacity);railScroll=clamp(railScroll,0,railMax);
        float y=92;
        auto folderRow=[&](int id,int group,const wstring& text,int amount,wchar_t glyph){
            bool on=book.group==group&&book.tag.empty();
            Box b{10,y,rail-20,32};
            if(on)c.box(b,7,fg,dark?.13f:.09f);
            zone(b,id);
            c.sym(glyph,{14,y,33,32},16,yellow);
            c.text(text,{48,y,117,32},14,fg,on?600:450);
            c.text(to_wstring(amount),{165,y,24,32},12,sub,400,2);
            y+=35;
        };
        folderRow(10,-1,ru(L"Все заметки"),live,0xe8b7);
        for(int i=railScroll;i<min(int(count.size()),railScroll+capacity);i++)
            folderRow(100+i,i,book.folders[i],count[i],0xe8b7);
        folderRow(11,-2,ru(L"Корзина"),removed,0xe74d);
        if(!tags.empty()){
            y+=15;
            c.text(ru(L"Теги"),{19,y,175,23},13,sub,550);y+=30;
            float x=16;
            for(int j=0;j<int(tags.size());j++){
                float width=min(172.f,22+Canvas::textWidth(tags[j],12.5f,500));
                if(x+width>rail-9){x=16;y+=34;}
                if(y>h-123)break;
                Box b{x,y,width,27};zone(b,200+j);
                if(book.tag==tags[j])c.box(b,8,active);
                else c.box(b,8,fg,.075f);
                c.text(tags[j],{x+6,y,width-12,27},12.5,fg,500,1);
                x+=width+5;
            }
        }
        newFolder={21,h-45,136,24};
        if(adding){
            c.box({13,h-51,151,34},8,paper);c.box({13,h-51,151,34},8,yellow,1,1.5);
            zone({168,h-51,34,34},13);c.sym(0xe73e,{168,h-51,34,34},18,yellow);
        }else{
            zone({10,h-48,189,36},12);
            c.sym(0xe8f4,{12,h-48,36,36},16,sub);
            c.text(ru(L"Новая папка"),{49,h-48,142,36},14,fg,500);
        }
        c.text(ru(L"Без шифрования"),{19,h-83,176,25},12,sub);
        wstring caption=!book.tag.empty()?book.tag:book.group==-1?ru(L"Все заметки"):book.group==-2?ru(L"Корзина"):book.folders[book.group];
        c.text(caption,{rail+20,0,195,56},17,fg,650);
        tool(split-52,20,0xe70f,true,yellow);
        Box field{rail+14,70,split-rail-28,32};
        c.box(field,9,dark?0x3b3b40:0xeceef0);
        c.sym(0xe721,{field.x+5,70,28,32},14,sub);
        search={field.x+35,76,field.w-43,22};
        if(sample)c.text(ru(L"Поиск"),{search.x,70,search.w,32},14,sub);
        auto ids=book.visible();
        int rows=max(1,int((h-144)/84));
        scrollMax=max(0,int(ids.size())-rows);book.scroll=clamp(book.scroll,0,scrollMax);
        c.text(ru(L"Заметок  ·  ")+to_wstring(ids.size()),{rail+15,h-31,split-rail-30,25},12,sub,450,1);
        for(int j=book.scroll;j<min(int(ids.size()),book.scroll+rows);j++){
            int id=ids[j];auto& e=book.items[id];
            float row=115+(j-book.scroll)*84;
            Box b{rail+9,row,split-rail-18,80};
            if(id==book.current)c.box(b,10,active);
            else if(j!=book.scroll&&ids[j-1]!=book.current)c.line(rail+23,row-2,split-18,row-2,.8,edge);
            zone(b,1000+id,false);if(hot==1000+id)c.box(b,10,fg,.05f);
            tm tm{};time_t stamp=e.changed;localtime_s(&tm,&stamp);
            bool now=tm.tm_year+1900==today.wYear&&tm.tm_mon+1==today.wMonth&&tm.tm_mday==today.wDay;
            wstring time=now?two(tm.tm_hour)+L":"+two(tm.tm_min):dotted()?to_wstring(tm.tm_mon+1)+L"/"+to_wstring(tm.tm_mday):two(tm.tm_mday)+L"."+two(tm.tm_mon+1);
            c.text(e.heading(),{rail+24,row+5,214,26},15.5f,fg,650);
            if(e.pinned)c.sym(0xe718,{split-45,row+4,30,26},13,yellow);
            c.text(time,{rail+24,row+30,49,21},13,fg,450);
            c.text(e.excerpt(),{rail+76,row+30,188,21},13,sub);
            c.sym(0xe8b7,{rail+22,row+52,22,21},13,sub);
            c.text(book.folders[e.folder],{rail+49,row+52,204,21},12,sub);
        }
        if(ids.empty())c.text(book.query.empty()?ru(L"Здесь пока пусто"):ru(L"Ничего не найдено"),
                              {rail+10,160,split-rail-20,45},15,sub,500,1);
        tool(split+13,21,selected&&selected->trash?0xe7a7:0xe74d,selected);
        tool(split+59,22,0xe718,editing,selected&&selected->pinned?yellow:0);
        tool(split+105,23,0xe8fd,editing);
        tool(split+151,24,0xe9d5,editing);
        tool(split+197,25,0xe8b7,editing);
        tool(split+243,28,0xe8d2,editing);
        tool(w-94,26,0xe72d,selected);
        tool(w-48,27,0xe721);
        title={split+33,109,right-66,43};
        body={split+33,163,right-63,h-210};
        if(selected){
            auto& e=*selected;
            tm stamp{};time_t value=e.changed;localtime_s(&stamp,&value);
            wstring when=dayMonth(stamp.tm_mday,stamp.tm_mon+1,1900+stamp.tm_year)+ru(L" г. в ")+two(stamp.tm_hour)+L":"+two(stamp.tm_min);
            c.text(when,{split+8,65,right-16,26},13,sub,400,1);
            if(sample){
                c.text(e.heading(),title,26,fg,650);
                float py=body.y;size_t start=0;
                while(start<e.body.size()&&py<body.y+body.h-21){
                    size_t end=e.body.find(L'\n',start);
                    wstring line=e.body.substr(start,end-start);
                    if(!line.empty()&&line.back()=='\r')line.pop_back();
                    c.text(line,{body.x,py,body.w,23},16,line.starts_with(L"#")?yellow:fg,450);
                    if(end==wstring::npos)break;
                    start=end+1;py+=23;
                }
            }
            c.text(book.failed?ru(L"Ошибка записи · Ctrl+S"):book.dirty?ru(L"Сохранение…"):book.backupFailed?ru(L"Копия недоступна"):
                e.trash?ru(L"Удалится через ")+to_wstring(max<int64_t>(0,Book::keepDays-(time(nullptr)-e.removed)/86400))+ru(L" дн. · ↶ восстановить"):ru(L"Сохранено на этом ПК"),
                {split+25,h-35,right-50,25},12,book.failed?0xe04f46:sub,450,2);
        }else{
            icon(c,Notes,split+right*.5f-31,h*.45f-76,62);
            c.text(ru(L"Новая заметка"),{split,h*.45f,right,34},21,fg,650,1);
            c.text(L"Ctrl + N",{split,h*.45f+36,right,24},14,sub,450,1);
            zone({split+right*.5f-118,h*.45f-80,236,150},20);
        }
    }
};
static void example(Canvas& c,bool dark){
    bool before=prefs.dark;prefs.dark=dark;
    View v;auto& b=v.book;
    b.folders={ru(L"Заметки"),ru(L"Проекты"),ru(L"Путешествия"),ru(L"Личное")};
    b.items={
        {ru(L"Выходные в горах"),ru(L"Утренний поезд отправляется в 07:40.\r\nВстретимся у большого табло в центре зала.\r\n\r\nЧто взять с собой\r\n\r\n☑  Билеты и карту маршрута\r\n☑  Заряженный фотоаппарат\r\n☐  Термос с чаем\r\n☐  Дождевик\r\n\r\nНа закате поднимемся к смотровой площадке.\r\n\r\n#поездка  #лето"),2,true},
        {ru(L"Книги на лето"),ru(L"Список для отпуска"),3},
        {ru(L"Идеи для рабочего стола"),ru(L"Собрать палитру из фотографий"),1},
        {ru(L"Три маршрута по городу"),ru(L"Парк, набережная и старый маяк"),2},
        {ru(L"Список покупок"),ru(L"☐  Кофе"),0},
        {ru(L"Эскизы"),ru(L"Вариант с тёмным фоном"),1,false,true}
    };
    for(size_t i=1;i<b.items.size();i++)b.items[i].changed-=i*37800;
    b.current=0;v.paint(c,float(c.width),float(c.height),true);prefs.dark=before;
}
}
