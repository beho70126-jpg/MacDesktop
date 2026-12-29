#pragma once
enum Item {
    Files, Apps, Web, Editor, Mail, Clock, Photos, Camera, Calendar, Account, Tasks,
    Notes, Music, Videos, Paint, Calc, Capture, Store, Terminal, Windows, Settings, Downloads, Bin, Count
};
static const wchar_t* names[]={
    ru(L"Файлы"), ru(L"Приложения"), ru(L"Браузер"),ru(L"Блокнот"),ru(L"Почта"),ru(L"Экран часов"),
    ru(L"Изображения"),ru(L"Камера"),ru(L"Календарь"),ru(L"Учётная запись"),ru(L"Диспетчер задач"),
    ru(L"Заметки"),ru(L"Музыка"),ru(L"Видео"),L"Paint",ru(L"Калькулятор"),ru(L"Снимок экрана"),ru(L"Магазин"),
    ru(L"Терминал"),ru(L"Параметры Windows"),ru(L"Настройки"),ru(L"Загрузки"),ru(L"Корзина")
};

static void folderIcon(Canvas& c,bool arrow){
    c.grad({5,14,46,20},5,0x31bafa,0x0586da);
    c.grad({5,9,21,12},4,0x4ccafa,0x23a9ec);
    c.box({9,17,38,25},3,0xd7efff);
    c.grad({4,19,48,30},4,0x83e2ff,0x1a9ff6);
    c.line(8,20,48,20,.9,white,.65);
    if(arrow){
        c.line(28,25,28,41,2.5,0x0a71b9);
        c.poly({{21,34},{28,41},{35,34}},0x0a71b9,1,2.5);
    }
}
inline bool binFull=false;
static void icon(Canvas& c,int i,float x,float y,float side){
    Transform t(c,at(x,y,side/56));
    if(i==Downloads){folderIcon(c,true);return;}
    if(i==Bin){
        c.ellipse(28,49,16,4,0x161727,.22);
        c.poly({{8,9},{48,9},{43,47},{38,50},{18,50},{13,47}},0xdbe2eb,.8);
        for(int j=0;j<6;j++)c.line(13+j*6,15,17+j*4.5f,45,1.4,white,.53);
        c.ellipse(28,10,20,6,0x85909b,.94);
        if(binFull){
            c.poly({{13,11},{17,2},{27,5},{30,12}},0xf4f6fa);c.poly({{26,12},{31,1},{41,4},{43,11}},0xe3e8f0);
            c.poly({{20,12},{27,6},{36,8},{37,13}},white);c.line(19,7,25,9,1,0xb4bdc9);c.line(32,5,38,7,1,0xb4bdc9);
        }
        c.ellipse(28,10,20,6,white,.9,1.8);
        c.ellipse(28,47,14,3,white,.36);
        return;
    }
    constexpr Color colors[][2]={
        {0x59dbff,0x067cff},{0xfdfdff,0xc3c6cf},{0x3fd6ff,0x1057da},{0x63ed7d,0x0bb759},
        {0x0b78fc,0x51d6ff},{0x24315a,0x10112b},{0xffffff,0xeceeff},{0x7be976,0x07b949},
        {0xffffff,0xf4f4f7},{0xc6ab8c,0x928475},{0xffffff,0xf5f6ff},{0xffd947,0xffb301},
        {0xff6986,0xf41e46},{0x44444e,0x0e1017},{0xffb144,0xff544a},{0x57576a,0x1f2030},
        {0x9c72fb,0x5830cf},{0x38d3ff,0x0069e5},{0x444b62,0x101526},{0x45e6fd,0x015bea},
        {0xd5dae2,0x959ba5}
    };
    c.box({0,2,56,56},13,0,.17);
    c.box({-1,1,58,58},14,0,.06);
    c.grad({0,0,56,56},13,colors[i][0],colors[i][1]);
    c.box({.6,.6,54.8,54.8},12.5,white,.5,1.2);
    switch(i){
    case Files:
        c.path({33,1},[](auto s){
            s->AddLine({43,1});s->AddBezier({{52,1},{55,6},{55,14}});
            s->AddLine({55,43});s->AddBezier({{55,51},{50,55},{43,55}});
            s->AddLine({31,55});s->AddBezier({{21,36},{24,19},{33,1}});
        },0xe6f6ff);
        c.line(14,18,14,24,3,0x183966);c.line(40,18,40,24,3,0x183966);
        c.path({11,34},[](auto s){s->AddBezier({{19,43},{35,44},{45,32}});},0x183966,1,2.7);break;
    case Apps:{
        unsigned colors[]={0xff536e,0xffba37,0x65da77,0x1698ff,0xaa63ee,0x25bbce,0x4a5c8c,0xf37d27,0xf54080};
        for(int n=0;n<9;n++){c.box({9.f+n%3*13,9.f+n/3*13,11,11},3,colors[n]);}break;}
    case Web:
        c.dot(28,28,22,white,.94,2);
        for(int j=0;j<36;j++){
            Transform spin(c,Matrix::Rotation(j*10,{28,28}));
            c.line(28,9,28,j%3==0?12:10,1,white,.87);
        }
        c.poly({{9,45},{30,31},{26,25}},white);
        c.poly({{47,11},{30,31},{26,25}},0xff4240);
        c.dot(28,28,1.6,0x3a57a3);break;
    case Editor:
        c.box({9,10,38,33},11,white);c.poly({{15,38},{14,48},{26,41}},white);
        for(int j=0;j<3;j++){c.line(17,20+j*6,j==2?29:39,20+j*6,2.2,0x21be69);}break;
    case Mail:
        c.box({7,14,42,29},4,white);c.poly({{8,17},{28,32},{48,17}},0x378ef6,1,2);
        c.line(9,41,21,28,1.4,0x4eabff);c.line(47,41,35,28,1.4,0x4eabff);break;
    case Clock:
        c.dot(28,28,23,white);
        for(int j=0;j<12;j++){
            Transform spin(c,Matrix::Rotation(j*30,{28,28}));c.line(28,8,28,10,1.4,ink);
        }
        c.line(28,28,17,21,2.7,ink);c.line(28,28,38,14,2.3,ink);
        c.line(28,28,32,46,1.2,0xff5524);c.dot(28,28,2,0xff5524);break;
    case Photos:{
        unsigned hues[]={0xff972b,0xffcd0a,0x65d64d,0x15cfcf,0x067bfe,0x754dee,0xf94aad,0xff5144};
        for(int j=0;j<8;j++){
            Transform spin(c,Matrix::Rotation(j*45,{28,28}));
            c.ellipse(28,15,6.1,11.5,hues[j],.81);
        }
        c.dot(28,28,3,white,.83);break;}
    case Camera:
        c.box({7,16,30,25},6,white);c.poly({{39,22},{49,16},{49,41},{39,35}},white);break;
    case Calendar:{
        wstring day=days[today.wDayOfWeek];CharUpperBuffW(day.data(),day.size());
        c.text(day,{0,1,56,17},12,0xff363b,650,1);
        c.text(to_wstring(today.wDay),{0,11,56,44},35,ink,350,1);break;}
    case Account:
        c.dot(27,28,19,0x6f5842,.53);c.dot(27,21,7,0xfdf1dc);
        c.ellipse(27,37,12,7,0xfdf1dc);
        for(int j=0;j<3;j++){c.box({51,10.f+j*12,5,11},1,j==0?0xff6262:j==1?0xffcf33:0x54e8ac);}break;
    case Tasks:
        for(int j=0;j<3;j++){
            Color f=j==0?0xff4c46:j==1?0x1e98ff:0xffb200;
            c.dot(13,14+j*14,5,f,1,1.4);c.dot(13,14+j*14,3,f);
            c.line(24,14+j*14,46,14+j*14,1.5,0xb9c3cc);
        }break;
    case Notes:
        c.path({.8,15},[](auto s){s->AddLine({55.2f,15});s->AddLine({55.2f,42});
            s->AddBezier({{55,51},{50,55},{43,55}});s->AddLine({13,55});
            s->AddBezier({{5,55},{1,50},{.8f,42}});},white);
        for(int j=0;j<4;j++){c.line(6,22+j*9,50,22+j*9,1,0xd9dbde);}break;
    case Music:
        c.poly({{20,14},{42,9},{42,17},{20,22}},white);
        c.line(21.4,17,21.4,40,3,white);c.line(40.6,14,40.6,36,3,white);
        c.ellipse(15.5,41,7.5,5.6,white);c.ellipse(34.5,37,7.5,5.6,white);break;
    case Videos:
        c.poly({{19,12},{44,28},{19,44}},white);break;
    case Paint:
        c.poly({{12,38},{35,10},{46,19},{22,45}},0xffedc2);
        c.line(19,39,38,16,5,white);c.poly({{12,38},{9,49},{22,45}},ink);break;
    case Calc:
        for(int n=0;n<4;n++)c.dot(16+n%2*23,16+n/2*23,10,n==3?0xff9a07:0x868995);
        c.line(11,16,21,16,2,white);c.line(16,11,16,21,2,white);c.line(34,16,44,16,2,white);
        c.line(12,35,20,43,2,white);c.line(20,35,12,43,2,white);
        c.line(35,37,43,37,2,white);c.line(35,41,43,41,2,white);break;
    case Capture:
        c.box({9,16,38,27},6,white);c.box({17,12,20,10},4,white);
        c.dot(28,29,10,0x8152de);c.dot(28,29,7,white);c.dot(42,21,2,0x8152de);break;
    case Store:
        c.box({11,19,34,26},4,white);c.dot(28,19,9,white,1,3);
        c.poly({{24,25},{35,32},{24,39}},0x168afb);break;
    case Terminal:
        c.poly({{12,16},{23,27},{12,38}},white,1,3.8);c.line(28,38,43,38,3,white);break;
    case Windows:
        for(int j=0;j<4;j++){c.box({11.f+j%2*18,11.f+j/2*18,16,16},1,white);}break;
    case Settings:
        c.dot(28,28,23,0x4b505a);
        for(int j=0;j<16;j++){
            Transform spin(c,Matrix::Rotation(j*22.5,{28,28}));
            c.line(28,8,28,13,3.5,0xcdd1d9);
        }
        c.dot(28,28,14,0xe7ebf1,1,3);c.dot(28,28,10,0x9399a3,1,3);
        c.dot(28,28,6,0x272c36);break;
    }
}
