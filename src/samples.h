#pragma once
#include "workspace.h"
#include "quick.h"
#include "launcher.h"
#include "capsule.h"
#include "sound.h"
#include "notes-view.h"
#include "calc.h"
#include "shoot.h"
#include "menu.h"
#include "setup.h"
#include "hello.h"
#include "player.h"
static void clockSample(Canvas& c){
    screensaver(c,1920,1080,L"Пользователь");
    Transform tr(c,at((1920-PowerRow::width*1.35f)/2,1080-160*1.35f,1.35f));powerRow.draw(c);
}
// What is drawn so far becomes the picture under the glass.
static void mirror(Canvas& c){
    Matrix m;c.rt->GetTransform(&m);c.rt->EndDraw();GdiFlush();
    c.behind=Shot::from(c.pixels,c.width,c.height,{0,0,c.width,c.height});c.rt->BeginDraw();c.rt->SetTransform(m);
}
static void renderDesk(Canvas& scene,int side){
    prefs.side=side;
    scene.photo({0,0,1920,1080},3);mirror(scene);
    topBar(scene,1920);
    capsule.measure(1920);capsule.snap();
    if(capsule.visible()){
        Transform tr(scene,at((1920-Capsule::width)*.5,0));capsule.draw(scene);
    }
    float left=side==2?90:18;
    for(int i=0;i<3;i++){
        Transform t(scene,at(left+(i==1?198:0),barHeight()+19+(i==2?198:0)));
        widget(scene,i);
    }
    layout.fit(1920,1080,1080,1);
    Transform t(scene,at(layout.x,layout.y));
    layout.draw(scene);
    {Transform back(scene,at(-layout.x,-layout.y));mirror(scene);}
}
// Shared by the running program and the previews.
static void separator(HMENU m){AppendMenuW(m,MF_SEPARATOR,0,nullptr);}
static void appMenu(HMENU m){
    menu::add(m,94,ru(L"Меню программ"),0xe80a);menu::add(m,200+Apps,ru(L"Приложения"),0xe71d);menu::add(m,200+Files,ru(L"Файлы"),0xe8b7);
    menu::add(m,200+Notes,ru(L"Заметки"),0xe70b);menu::add(m,146,ru(L"Таймер"),0xe916);menu::add(m,78,ru(L"Погода"),0xe706);separator(m);
    menu::add(m,1000+DoShoot,ru(L"Снимок экрана"),0xe722);menu::add(m,1000+DoPick,ru(L"Пипетка"),0xef3c);menu::add(m,1000+DoFilm,ru(L"Запись экрана"),0xe714);
    menu::add(m,1000+DoVoice,ru(L"Диктофон"),0xe720);menu::add(m,1000+DoAlarms,ru(L"Будильники…"),0xea8f);menu::add(m,1000+DoEmoji,ru(L"Эмодзи"),0xe76e);separator(m);
    menu::add(m,200+Settings,ru(L"Настройки MacDesktop…"),0xe713);menu::add(m,106,ru(L"Цвет и заставка…"),0xe790);menu::add(m,107,ru(L"Виджеты…"),0xe8a9);menu::add(m,108,L"Dynamic Island…",0xe8d6);menu::add(m,109,ru(L"Док…"),0xe90e);menu::add(m,110,ru(L"Верхняя панель…"),0xe700);
    menu::add(m,93,ru(L"Анимации…"),0xe768);menu::add(m,79,ru(L"Система и защита…"),0xea18);separator(m);
    menu::add(m,38,ru(L"Экран часов и питание"),0xe917);menu::add(m,Launcher::Lock+400,ru(L"Заблокировать\tWin+L"),0xe72e);
    menu::add(m,8,ru(L"Выйти из MacDesktop"),0xe711);
}
static void windowMenu(HMENU m,bool top){
    menu::add(m,70,ru(L"Свернуть"),0xe921);menu::add(m,71,ru(L"Развернуть / восстановить"),0xe922);menu::add(m,524,ru(L"Расположить…"),0xe7c4);
    menu::add(m,520,ru(L"Поверх всех окон"),0xe840,top?MF_CHECKED:0);menu::add(m,521,ru(L"Затемнять остальные"),0xe793,prefs.on[DimOthers]?MF_CHECKED:0);separator(m);
    menu::add(m,522,prefs.on[WindowKeys]?ru(L"Все окна\tCtrl+Alt+Пробел"):ru(L"Все окна"),0xe8a9);
    menu::add(m,525,ru(L"Запомнить расстановку"),0xe74e);menu::add(m,526,ru(L"Вернуть расстановку"),0xe7a7);separator(m);
    menu::add(m,72,ru(L"Закрыть окно"),0xe8bb);
}
static void viewMenu(HMENU m){
    auto add=[&](int id,const wstring& title,wchar_t glyph,bool on=false){menu::add(m,id,title.c_str(),glyph,on?MF_CHECKED:0);};
    add(30,ru(L"Док снизу"),0xe90e,!prefs.side);add(31,ru(L"Док справа"),0xe90d,prefs.side==1);add(32,ru(L"Док слева"),0xe90c,prefs.side==2);
    add(33,ru(L"Увеличение значков"),0xe8a3,prefs.zoom);add(37,ru(L"Автоскрытие дока"),0xe7b3,prefs.autoHide);separator(m);
    for(int j=0;j<4;j++)add(150+j,wstring(barNames[j])+ru(L" верхняя панель"),j==0?0xe91f:j==1?0xe73b:j==2?0xe739:0xe8a9,prefs.panel&&prefs.bar==j);
    add(34,ru(L"Скрыть верхнюю панель"),0xed1a,!prefs.panel);separator(m);
    add(163,ru(L"Капсула отдельно от панели"),0xe8d6,prefs.solo);add(164,ru(L"Капсула в полноэкранных программах"),0xe740,prefs.islandFull);separator(m);
    add(35,ru(L"Виджеты"),0xe80a,prefs.widgets);add(185,ru(L"Расставить виджеты…"),0xe7c2);add(160,ru(L"Фон MacDesktop поверх обоев"),0xeb9f,prefs.wall);
    add(161,ru(L"Меню MacDesktop по клавише Win"),0xe765,prefs.startMenu);add(162,ru(L"Экран MacDesktop после Win+L"),0xe72e,prefs.lockScreen);
    add(36,ru(L"Скрывать панель задач Windows"),0xe75b,prefs.hideTask);add(27,ru(L"Тёмная тема"),0xe708,prefs.dark);separator(m);
    add(200+Settings,ru(L"Настройки…"),0xe713);add(8,ru(L"Выйти из MacDesktop"),0xe711);
}
static int samples(){
    CoInitialize(nullptr);startGraphics();GetLocalTime(&today);defaultOrder();

    CreateDirectoryW(L"previews",nullptr);
    {
        Canvas scene(1920,1080);
        running[Files]=true;activeName=ru(L"Рабочий стол");
        scene.begin();renderDesk(scene,0);scene.end();scene.save(L"previews\\01-desktop.png");
        scene.begin();renderDesk(scene,1);scene.end();scene.save(L"previews\\02-right.png");
        scene.begin();clockSample(scene);scene.end();scene.save(L"previews\\03-clock.png");
        prefs.dark=true;prefs.art=2;prefs.accent=1;prefs.iconSize=42;prefs.autoHide=true;
        scene.begin();renderDesk(scene,0);
        {Transform tr(scene,at(1920-barMargin(1920)-Quick::width-3,barHeight()-3));quick.level=.58f;quick.draw(scene,motion::now());}
        scene.end();scene.save(L"previews\\09-controls.png");
        quick.search=true;quick.query=L"к";quick.match();
        scene.begin();renderDesk(scene,0);
        {Transform tr(scene,at((1920-quick.w())/2,(1080-quick.h())/3));quick.draw(scene,motion::now());}
        scene.end();scene.save(L"previews\\12-search.png");
        capsule.timer.add(15,0);capsule.poll(94000);capsule.open=true;
        scene.begin();renderDesk(scene,0);scene.end();scene.save(L"previews\\14-timer.png");
        capsule={};
        capsule.song.title=L"После заката";capsule.song.artist=L"Северная студия";
        capsule.song.duration=240;capsule.song.position=115;capsule.song.sampled=GetTickCount64();
        capsule.song.playing=capsule.song.previous=capsule.song.toggle=capsule.song.next=true;
        capsule.open=capsule.player=capsule.demoArt=true;capsule.beat=384;
        scene.begin();renderDesk(scene,0);scene.end();scene.save(L"previews\\16-player.png");
        capsule.open=false;volume.set(.625f,false,0,false);
        scene.begin();renderDesk(scene,0);
        {Transform tr(scene,at(1920-barMargin(1920)-297-176,barHeight()-6));volume.draw(scene,0);}
        scene.end();scene.save(L"previews\\17-volume.png");
        capsule={};
        for(auto& app:Launcher::installed())
            if(app.id.find(L"_8wekyb3d8bbwe!")!=wstring::npos)launcher.apps.push_back(app);
        launcher.match();
        for(int i=0;i<min(28,int(launcher.view.size()));i++){
            auto path=L"shell:AppsFolder\\"+launcher.apps[launcher.view[i]].id;
            launcher.icons.s->ready[Thumbs::key(path,96)]=Thumbs::load(path,96);
        }
        launcher.selected=9;
        meteo::city=L"Берлин";meteo::current={L"Берлин",4,3,time(nullptr)};
        for(bool dark:{false,true}){
            prefs.dark=dark;
            scene.begin();renderDesk(scene,0);
            {Transform tr(scene,at((1920-Launcher::width)/2,layout.y+44-Launcher::height));launcher.draw(scene,0,L"Пользователь");}
            scene.end();scene.save(dark?L"previews\\21-start-dark.png":L"previews\\20-start.png");
        }
        prefs.bar=2;prefs.capsule=0;capsule.open=capsule.player=true;
        scene.begin();renderDesk(scene,0);scene.end();scene.save(L"previews\\24-island.png");
        capsule=Capsule{};capsule.song.title=L"После заката";capsule.song.artist=L"Северная студия";
        capsule.song.playing=true;capsule.demoArt=true;capsule.beat=384;capsule.fitSong();prefs.bar=3;
        scene.begin();renderDesk(scene,0);scene.end();scene.save(L"previews\\28-pills.png");
        scene.begin();renderDesk(scene,0);arrangePanel.hot=0;arrangePanel.draw(scene,1920,1080);
        for(int i=0;i<3;i++){Transform tr(scene,at(plan.x[i]+12.f+(i==1?1500:0),plan.y[i]+12.f));widget(scene,i);
            scene.box({-4,-4,i==2?386.f:188.f,188},32,accentColor(),1,2.5f);}
        scene.end();scene.save(L"previews\\29-arrange.png");
        capsule={};
        prefs.backdrop=1;
        meteo::city=L"Берлин";meteo::current={L"Берлин",4,3,time(nullptr)};meteo::current.night=true;
        const meteo::Day week[]={{80,9,4},{61,8,6},{3,8,5},{71,1,-3},{0,5,-1}};copy(begin(week),end(week),meteo::current.days);
        powerRow.hot=Launcher::Restart;
        scene.begin();clockSample(scene);scene.end();scene.save(L"previews\\11-alps.png");
        for(bool dark:{false,true}){
            prefs.dark=dark;prefs.bar=2;
            HMENU m=CreatePopupMenu();appMenu(m);
            menu::Popup p;p.read(m);DestroyMenu(m);p.hot=2;
            HMENU v=CreatePopupMenu();viewMenu(v);
            menu::Popup q;q.read(v);DestroyMenu(v);
            menu::Question ask;ask.title=ru(L"Выключить компьютер?");ask.lines={ru(L"Программы успеют спросить о несохранённом.")};
            ask.choices={ru(L"Выключить"),ru(L"Отмена")};ask.glyph=0xe7e8;ask.danger=true;ask.focus=1;ask.width=420;ask.height=218;
            scene.begin();renderDesk(scene,0);
            {Transform tr(scene,at(420,30));p.draw(scene);}
            {Transform tr(scene,at(760,30));q.draw(scene);}
            {Transform tr(scene,at(1250,330));ask.draw(scene);}
            scene.end();scene.save(dark?L"previews\\26-menus-dark.png":L"previews\\25-menus.png");
        }
        prefs=Pref{};
    }
    {
        Canvas strip(1920,860);
        strip.begin();
        for(int j=0;j<4;j++){
            prefs.dark=j%2;prefs.glass=j<2;prefs.side=0;
            Transform tr(strip,at(0,j*215.f));
            strip.photo({0,0,1920,215},3);
            strip.box({0,0,1920,215},0,0x131425,prefs.dark?.56f:.14f);mirror(strip);
            strip.text(wstring(prefs.glass?L"Liquid Glass":L"Матовый")+(prefs.dark?L"   /   Тёмный":L"   /   Светлый"),
                       {88,14,450,44},21,white,600);
            layout.fit(1920,1080,1080,1);
            layout.zoom[9]=layout.zoom[13]=.15;layout.zoom[10]=layout.zoom[12]=.57;layout.zoom[11]=1;
            Transform pos(strip,at(layout.x,188-layout.h));
            layout.draw(strip);
        }
        strip.end();strip.save(L"previews\\07-docks.png");
    }
    {
        // The user's own programs, dividers, unread messages, a download and a full bin.
        Canvas strip(1920,430);prefs={};
        int n=0;
        for(auto& app:launcher.apps)if(n<4&&addPin({L"shell:AppsFolder\\"+app.id,L"",app.name},4+n*3)){
            dockPics.s->ready[Thumbs::key(pins.back().target,128)]=Thumbs::load(pins.back().target,128);n++;}
        order.insert(order.begin()+4,Divider);order.insert(order.begin()+14,Divider);
        badges[Count]=3;badges[Count+1]=128;transfer.active=true;transfer.grown=GetTickCount64();transfer.size=235000000;binFull=true;
        strip.begin();
        for(int j=0;j<2;j++){
            prefs.dark=j;Transform tr(strip,at(0,j*215.f));strip.photo({0,0,1920,215},3);mirror(strip);
            layout.fit(1920,1080,1080,1);Transform pos(strip,at(layout.x,208-layout.h));layout.draw(strip);
        }
        strip.end();strip.save(L"previews\\35-own-dock.png");
        badges.fill(0);binFull=false;
        // The capsule: download, stopwatch, several timers, microphone and speed.
        Canvas sheet(1500,880);sheet.begin();sheet.photo({0,0,1500,880},6);prefs=Pref{};prefs.on[NetSpeed]=true;net.busy=4;net.speed=12400000;
        for(int j=0;j<8;j++){
            Capsule show;show.room=500;show.right=250;show.poll(1000);
            transfer.active=j==0;privacy.mic=j==1||j==3;privacy.camera=j==2;
            if(j==1||j==5)show.lap.toggle(1000);
            if(j==2||j==3||j==6||j==7)show.timer.add(15,1000);
            if(j==3||j==6){show.others.resize(2);show.others[0].add(4,1000);show.others[1].add(30,1000);}
            show.open=j>3;show.laps=j==5;show.adding=j==7;
            if(j==4){show.player=show.demoArt=true;show.song={L"",L"После заката",L"Северная студия",true,true,true,true,true,115,240,GetTickCount64()};prefs.on[CoverTone]=true;show.coverTone=0x5f9dff;show.beat=384;}
            show.poll(62400);show.snap();
            Transform pos(sheet,at((j%2)*750.f+25,(j/2)*215.f+15));show.draw(sheet);
            prefs.on[CoverTone]=false;
        }
        sheet.end();sheet.save(L"previews\\36-capsules.png");
        transfer={};privacy={};net={};capsule={};
        {
            // The way of the second circle out of the capsule, and the opening itself.
            Canvas way(1500,700);way.begin();way.photo({0,0,1500,700},6);
            const auto city=meteo::city;const auto now=meteo::current;meteo::city=L"Город";meteo::current.code=3;meteo::current.degree=7;
            for(int j=0;j<8;j++){
                Capsule show;show.room=500;show.right=250;show.poll(1000);show.snap();
                if(j<6)show.apart.value=.2f*(j+1);
                else{show.player=true;show.loud=.6f;show.demoArt=true;show.song={L"",L"После заката",L"Северная студия",true,true,true,true,true,115,240,GetTickCount64()};
                    show.open=true;show.snap();if(j==6){show.expand.value=.5f;show.expand.velocity=8;}}
                Transform pos(way,at((j%2)*750.f+25,j<6?(j/2)*70.f+15:260));show.draw(way);
            }
            way.end();way.save(L"previews\\67-drop.png");meteo::city=city;meteo::current=now;
            Canvas full(1920,1080);Capsule cap;cap.loud=.6f;cap.demoArt=true;cap.song={L"",L"После заката",L"Северная студия",true,true,true,true,true,115,240,GetTickCount64()};
            auto art=make_shared<vector<BYTE>>(128*128*4);
            {Canvas a(128,128);a.begin();a.photo({0,0,128,128},6);a.end();GdiFlush();memcpy(art->data(),a.pixels,art->size());}
            {Canvas a(512,512);a.begin();a.photo({0,0,512,512},6);a.end();GdiFlush();cap.song.large=make_shared<vector<BYTE>>((BYTE*)a.pixels,(BYTE*)a.pixels+512*512*4);}
            cap.song.art=art;FullPlayer face;face.hot=FullPlayer::Line;full.begin();face.draw(full,cap);full.end();full.save(L"previews\\68-player.png");
            // The light of the pointer on the dock, and a pale widget next to a bright one.
            Canvas desk(1200,420);desk.begin();desk.photo({0,0,1200,420},6);desk.end();GdiFlush();
            layout.fit(1200,420,420,1);Canvas dock(layout.w,layout.h);dock.behind=Shot::from(desk.pixels,1200,420,{0,0,1200,420});dock.originX=layout.x;dock.originY=layout.y;
            dock.light={layout.base.x+190,layout.base.y+6,1,1};dock.begin();layout.draw(dock);dock.end();
            Canvas card(204,204),faint(204,204);card.begin();{Transform tr(card,at(12,12));widget(card,MonthW);}card.end();GdiFlush();
            motion::pale((DWORD*)faint.pixels,(const DWORD*)card.pixels,204*204,1);
            auto put=[&](Canvas& from,int x,int y){BLENDFUNCTION b{AC_SRC_OVER,0,255,AC_SRC_ALPHA};GdiFlush();AlphaBlend(desk.dc,x,y,from.width,from.height,from.dc,0,0,from.width,from.height,b);};
            put(dock,layout.x,layout.y);put(card,380,20);put(faint,620,20);GdiFlush();desk.save(L"previews\\69-light.png");
        }
        Canvas page(1060,640);
        for(bool dark:{false,true}){
            prefs.dark=dark;prefs.on[DockGroups]=prefs.on[DockSets]=dark;spaceUI.page=dark?DockPage:IslandPage;spaceUI.hot=-1;
            page.begin();spaceUI.paint(page,1060,640);page.end();page.save(dark?L"previews\\37-dock-page.png":L"previews\\38-island-page.png");
        }
        // The pages of the control centre and the settings of the bar.
        defaultOrder();prefs={};prefs.zone[0]=18;prefs.zone[1]=20;prefs.on[BarZone]=true;prefs.logo=2;
        barLanguage=L"RU";bluetoothHere=true;load.cpu=37;load.ram=91;
        mixer.outputs={{L"",L"Наушники (USB Audio)",true},{L"",L"Динамики монитора",false}};
        mixer.apps={{L"Chrome",.8f,{}},{L"Discord",.45f,{}},{L"Spotify",1,{}},{L"Звуки Windows",.3f,{}}};
        Canvas centre(1260,740);static Track played{L"",L"После заката",L"Северная студия",true,true,true,true,true,115,240,GetTickCount64()};
        for(bool dark:{false,true}){
            prefs.dark=dark;quick={};quick.level=.58f;quick.light=dark?-1:70;quick.saver=true;awake=dark;quick.song=&played;
            centre.begin();centre.photo({0,0,1260,740},dark?6:3);mirror(centre);
            for(int j=0;j<3;j++){quick.page=j;Transform tr(centre,at(20+j*410.f,54));quick.draw(centre,0);}
            {Transform tr(centre,at(0,0));topBar(centre,1260);}
            centre.end();centre.save(dark?L"previews\\40-centre-dark.png":L"previews\\39-centre.png");
        }
        awake=false;mixer.clear();quick={};
        {
            // Every new widget, light and dark.
            Canvas all(1260,860);Track song{L"",L"После заката",L"Северная студия",true,true,true,true,true,115,240,GetTickCount64()};song.sampled=GetTickCount64();
            planner.todos={{L"Купить молоко"},{L"Доделать отчёт к пятнице"},{L"Позвонить маме"},{L"Полить цветы",true}};
            gadgets.noteTitle=L"Идеи на выходные";gadgets.noteText=L"Съездить на озеро, разобрать фотографии и наконец приготовить пиццу по новому рецепту.";
            gadgets.disks={{L"C:",.81,L"94 ГБ"},{L"D:",.35,L"612 ГБ"},{L"E:",.93,L"41 ГБ"}};gadgets.gpu=62;gadgets.song=&song;
            meteo::city=L"Берлин";meteo::current={L"Берлин",4,61,time(nullptr)};meteo::known=true;meteo::cityLat=52.52;meteo::cityLon=13.4;
            const int codes[]={61,61,3,2,0,0,71,95};for(int i=0;i<8;i++)meteo::current.hours[i]={codes[i],(17+i)%24,5-i};
            rates::perDollar={{"USD",1},{"EUR",.92},{"RUB",91.4},{"GBP",.79}};
            for(bool dark:{false,true}){
                prefs.dark=dark;all.begin();all.photo({0,0,1260,860},dark?6:2);
                float x=20,y=20;
                for(int i=NoteW;i<WidgetKinds;i++){
                    float w=widgetWide[i]?378:180;if(x+w>1250){x=20;y+=198;}
                    Transform tr(all,at(x,y));widget(all,i);x+=w+18;
                }
                all.end();all.save(dark?L"previews\\43-gadgets-dark.png":L"previews\\42-gadgets.png");
            }
            spaceUI.page=ExtraPage;page.begin();spaceUI.paint(page,1060,640);page.end();page.save(L"previews\\45-extra-page.png");
            spaceUI.page=Manager;
            {
                auto& u=spaceUI;u.folders.resize(7);auto before=u.entries;auto tabs=u.tabs;auto notify=u.listing.notify;u.tabs={Tab(L"C:\\Фото")};u.tab=0;
                u.entries={{L"Альбом 2025",true},{L"Горы",true},{L"Море",true},{L"закат.jpg",false,3400000},{L"план поездки.txt",false,1900},{L"смета.xlsx",false,48000}};
                u.rebuild=true;u.chosen=1;u.failed=false;prefs.on[FileColumns]=true;u.aboveItems={{L"Видео",true},{L"Документы",true},{L"Фото",true},{L"Музыка",true}};
                u.belowPath=L"C:\\Фото\\Горы";u.belowItems={{L"Альпы",true},{L"вершина.jpg",false},{L"тропа.jpg",false}};
                tags.all={{L"C:\\Фото\\Море",4},{L"C:\\Фото\\закат.jpg",1}};
                page.begin();u.paint(page,1060,640);page.end();page.save(L"previews\\46-columns.png");prefs.on[FileColumns]=false;
                prefs.dark=false;u.tool=Space::Room;u.toolPath=L"D:\\Игры";
                u.digger.rows={{L"D:\\Игры\\Большая",true,94489280512},{L"D:\\Игры\\Старая",true,41875931136},{L"D:\\Игры\\Маленькая",true,9663676416},{L"D:\\Игры\\архив.zip",false,2147483648},{L"D:\\Игры\\readme.txt",false,2048}};
                page.begin();u.paint(page,1060,640);page.end();page.save(L"previews\\47-room.png");
                u.tool=Space::Rename;u.renaming.list={L"C:\\Фото\\IMG_2210.jpg",L"C:\\Фото\\IMG_2211.jpg",L"C:\\Фото\\IMG_2212.jpg"};u.renaming.pattern=L"Отпуск ##";
                page.begin();u.paint(page,1060,640);page.end();page.save(L"previews\\48-rename.png");prefs.dark=true;
                u.tool=Space::NoTool;u.renaming={};u.digger.rows.clear();u.chosen=-1;u.belowPath.clear();u.belowItems.clear();u.aboveItems.clear();tags.all.clear();
                u.entries=before;u.tabs=tabs;u.rebuild=true;u.listing.notify=notify;
                Canvas look(1000,500);look.begin();look.photo({0,0,1000,460},3);mirror(look);
                quick={};quick.search=true;quick.query=L"200+15%";quick.match();
                quick.draw(look,0);look.end();look.save(L"previews\\49-search-sum.png");quick={};
            }
            spaceUI.page=WidgetsPage;prefs.widgetOn[NoteW]=prefs.widgetOn[PlayerW]=true;plan.x[NoteW]=402;plan.y[NoteW]=53;plan.x[PlayerW]=402;plan.y[PlayerW]=251;
            page.begin();spaceUI.paint(page,1060,640);page.end();page.save(L"previews\\44-widgets-page.png");
            planner={};gadgets={};meteo::city.clear();meteo::current={};meteo::known=false;rates::perDollar.clear();prefs.dark=true;
        }
        {
            prefs={};prefs.dark=true;spaceUI.page=LookPage;page.begin();spaceUI.paint(page,1060,640);page.end();page.save(L"previews\\50-look-page.png");
            screen::sample={{{0,0,1920,1080,96},true,1},{{1920,240,1366,768,96},false,2},{{-1080,-300,1080,1920,96},false,3}};
            spaceUI.page=ScreensPage;page.begin();spaceUI.paint(page,1060,640);page.end();page.save(L"previews\\64-monitors.png");screen::sample.clear();
        spaceUI.page=Animation;page.begin();spaceUI.paint(page,1060,640);page.end();page.save(L"previews\\65-motion-page.png");
        {Canvas hi(1280,720);Greeting::behind(hi);hi.rt->BeginDraw();{Transform tr(hi,at(184,90,1.2f));Greeting::draw(hi,Greeting::ready);}hi.end();hi.save(L"previews\\66-hello.png");}
            spaceUI.page=Protection;page.begin();spaceUI.paint(page,1060,640);page.end();page.save(L"previews\\57-system-page.png");
            auto day=Moment::of(today);planner.events={{{day.year,day.month,day.day,15,30},L"Врач"},{{day.year,day.month,day.day,19,0},L"Кино с друзьями"},{{day.year,day.month,max(1,day.day-6)},L"Праздник"}};planner.alarms={{7,30,31,true,L""}};
            Canvas month(820,720);month.begin();month.photo({0,0,820,720},6);mirror(month);
            for(int j=0;j<2;j++){prefs.dark=j;quick={};quick.page=Quick::Month;Transform tr(month,at(10+j*405.f,20));quick.draw(month,0);}
            month.end();month.save(L"previews\\51-events.png");planner={};quick={};prefs.dark=true;
            Canvas screen(1920,1080);screen.begin();renderDesk(screen,0);Shooter s;s.shot=screen.behind;s.area={600,300,760,420};s.tool=Shooter::Arrow;s.hot=Shooter::Text;
            s.marks={{Shooter::Hide,640,340,860,430},{Shooter::Arrow,980,600,1200,430}};s.draw(screen);screen.end();screen.save(L"previews\\52-screenshot.png");
            calc::Window sample;calc::Window::wide=true;sample.sum.take(30);sample.sum.function(calc::Sin);Canvas frame(int(calc::Window::full()),calc::Window::height);
            frame.begin();sample.paint(frame);frame.end();frame.save(L"previews\\53-engineering.png");calc::Window::wide=false;
        }
        spaceUI.page=BarPage;page.begin();spaceUI.paint(page,1060,640);page.end();page.save(L"previews\\41-bar-page.png");
        barLanguage.clear();bluetoothHere=false;load={};prefs={};
    }
    {
        Canvas desk(1060,640);
        prefs=Pref{};prefs.dark=true;
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\04-apps.png");
        prefs.dark=false;
        spaceUI.page=Manager;
        spaceUI.folders={L"C:\\Users\\Home",L"Desktop",L"Downloads",L"Документы",L"Pictures",L"Music",L"Videos"};
        spaceUI.tabs={Tab(L"C:\\Users\\Home"),Tab(L"Документы")};
        for(auto name:{L"Видео",L"Документы",L"Загрузки",L"Избранное",L"Изображения",L"Музыка",L"Рабочий стол",L"Проекты",L"Сохранения"})
            spaceUI.entries.push_back({name,true});
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\05-files.png");
        spaceUI.list=true;
        spaceUI.entries={{L"Материалы",true},{L"Проект",true},{L"Встреча.txt",false,632},
            {L"Договор.pdf",false,16800},{L"Наброски.zip",false,6103000},{L"Пейзаж.png",false,1402510}};
        spaceUI.rebuild=true;spaceUI.chosen=5;prefs.dark=true;
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\15-list.png");
        spaceUI.page=Appearance;prefs.dark=false;
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\06-settings.png");
        spaceUI.page=Animation;prefs.dark=true;
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\08-animation.png");
        spaceUI.page=Gallery;prefs.accent=1;prefs.art=2;prefs.backdrop=1;
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\10-gallery.png");
        spaceUI.page=WidgetsPage;plan.move(1,1690,53);plan.changed=true;
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\30-widgets.png");
        spaceUI.page=IslandPage;prefs.dark=false;prefs.bar=3;prefs.solo=true;
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\31-island-page.png");
        prefs.bar=0;prefs.solo=false;
        spaceUI.page=AlbumsPage;prefs.dark=false;
        {
            const int views[]={2,6,3};
            for(int i=0;i<3;i++){
                Canvas shot(384,256);shot.begin();shot.photo({0,0,384,256},views[i]);shot.end();GdiFlush();
                auto p=make_shared<Picture>();p->w=384;p->h=256;
                p->px.assign((BYTE*)shot.pixels,(BYTE*)shot.pixels+384*256*4);
                spaceUI.albums.thumbs.s->ready[Thumbs::key(to_wstring(i),256)]=p;
            }
            auto set=[&](const wchar_t* name,int count,int from){
                Album a{name,{}};
                for(int i=0;i<count;i++)a.items.push_back({to_wstring((i+from)%3),0,i%7==4});
                spaceUI.albums.list.push_back(a);
            };
            set(L"Медиатека",62,0);set(L"Видео",8,1);set(L"Снимки экрана",23,2);set(L"Горы",12,1);set(L"Отпуск",9,2);set(L"Сохранённые",10,0);
        }
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\22-albums.png");
        spaceUI.albums.open(0);prefs.dark=true;
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\23-photos.png");
        spaceUI.albums={};
        spaceUI.page=WeatherPage;
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\13-weather.png");
        meteo::asking=true;meteo::searched=spaceUI.location=L"Берлин";spaceUI.focus=24;prefs.dark=false;
        meteo::found={{L"Берлин",L"Берлин, Германия"},{L"Берлин",L"Нью-Гэмпшир, США"},{L"Берлин",L"Нью-Джерси, США"}};
        desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\27-city.png");
    }
    {
        // The clocks, the tray and the page of the dock.
        prefs=Pref{};auto was=today;today.wHour=15;today.wMinute=47;today.wSecond=22;
        Canvas row(1040,460);row.begin();row.photo({0,0,1040,460},2);
        for(int d=0;d<2;d++)for(int i=0;i<int(size(clockFaces));i++){prefs.dark=d;prefs.clockFace=i;Transform tr(row,at(20+i*204,20+d*220));widget(row,ClockW);}
        row.end();row.save(L"previews\\57-clocks.png");today=was;
        prefs=Pref{};quick.search=false;quick.page=Quick::Tray;quick.trayItems.clear();
        for(auto id:{IDI_WARNING,IDI_INFORMATION,IDI_ERROR,IDI_QUESTION,IDI_SHIELD,IDI_APPLICATION,IDI_WARNING,IDI_INFORMATION}){traybox::Item one;one.tip=ru(L"Громкость");one.pic=traybox::picture(LoadIconW(nullptr,id));quick.trayItems.push_back(one);}
        quick.hot=Quick::TrayItem+1;quick.hover.snap(1);
        Canvas box(int(quick.w()),int(quick.h()));box.begin();box.photo({0,0,quick.w(),quick.h()},2);quick.draw(box,motion::now());box.end();box.save(L"previews\\58-tray.png");
        quick.trayItems.clear();quick.page=Quick::Centre;quick.hot=-1;
        Canvas desk(1060,640);spaceUI.page=DockPage;spaceUI.hot=-1;desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\59-dock-page.png");
        spaceUI.page=BarPage;desk.begin();spaceUI.paint(desk,1060,640);desk.end();desk.save(L"previews\\60-bar-page.png");
    }
    {
        // The same pictures in the morning, at noon, in the evening and at night.
        Canvas strip(1280,540);strip.begin();
        for(int j=0;j<3;j++)for(int i=0;i<4;i++)strip.photo({i*320.f,j*180.f,320,180},landscapes[j],(i==0?8:i==1?13:i==2?19:23)*60);
        strip.end();strip.save(L"previews\\34-daylight.png");
    }
    {
        calc::Window sample;
        for(int id:{1,2,8,0,int(calc::Multiply),3,int(calc::Add),4,5,int(calc::Comma),5})sample.sum.press(id);
        Canvas frame(calc::Window::width,calc::Window::height);
        frame.begin();sample.paint(frame);frame.end();frame.save(L"previews\\32-calculator-dark.png");
        sample.past={{L"1,280×3+45.5",3885.5},{L"573,495×0.705",404313.975},{L"200+10",210}};sample.listing=true;
        prefs.dark=false;frame.begin();sample.paint(frame);frame.end();frame.save(L"previews\\33-calculator.png");
    }
    {setup::Window sample;Canvas frame(int(setup::Window::width),int(setup::Window::height));frame.begin();sample.paint(frame);frame.end();frame.save(L"previews\\56-language.png");}
    for(int j=0;j<2;j++){
        setup::Window sample;sample.folder=L"D:\\Программы\\MacDesktop";sample.asking=false;sample.early=j;sample.done=j;sample.hot=j?-1:int(setup::Window::Go);
        Canvas frame(int(setup::Window::width),int(setup::Window::height));frame.begin();sample.paint(frame);frame.end();frame.save(j?L"previews\\55-setup-done.png":L"previews\\54-setup.png");
    }
    for(int j=0;j<3;j++){
        setup::Window sample;sample.folder=home=L"D:\\Программы\\MacDesktop";sample.asking=false;sample.present=sample.picking=true;sample.early=j<2;sample.fresh=!j;sample.was=L"1.2";
        sample.pick=j==1?setup::Window::Fix:setup::Window::Update;sample.hot=j?-1:int(setup::Window::Go);if(j==2){sample.picking=false;sample.done=sample.gone=true;}
        Canvas frame(int(setup::Window::width),int(setup::Window::height));frame.begin();sample.paint(frame);frame.end();frame.save((L"previews\\6"+to_wstring(j+1)+L"-setup-again.png").c_str());
    }
    {
        Canvas notesFrame(1160,714);
        notesFrame.begin();notes::example(notesFrame,false);notesFrame.end();notesFrame.save(L"previews\\18-notes.png");
        notesFrame.begin();notes::example(notesFrame,true);notesFrame.end();notesFrame.save(L"previews\\19-notes-dark.png");
    }
    stopGraphics();CoUninitialize();return 0;
}
