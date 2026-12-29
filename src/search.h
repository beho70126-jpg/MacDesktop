#pragma once
#include "launcher.h"
#include "gadgets.h"
// What the search understands besides names: sums, units, commands, files and notes.
// 1,234.5: in English and Chinese a comma before three digits only parts the thousands.
static bool grouping(const wchar_t* p){return dotted()&&iswdigit(p[1])&&iswdigit(p[2])&&iswdigit(p[3])&&!iswdigit(p[4]);}
struct Sum {
    const wchar_t* p;
    bool bad=false,sign=false; // sign: something was really calculated
    void gap(){while(*p==L' '||*p==0xa0)p++;}
    bool take(const wchar_t* any){gap();if(!*p||!wcschr(any,*p))return false;p++;return true;}
    double atom(){
        gap();
        if(take(L"(")){double v=sum();if(!take(L")"))bad=true;return v;}
        if(take(L"-−"))return -power();
        if(take(L"+"))return power();
        if(take(L"√")){sign=true;return sqrt(power());}
        static const pair<const wchar_t*,double(*)(double)> calls[]={
            {L"корень",sqrt},{L"корінь",sqrt},{L"wurzel",sqrt},{L"root",sqrt},{L"根号",sqrt},{L"sqrt",sqrt},{L"sin",[](double v){return sin(v*acos(-1)/180);}},{L"cos",[](double v){return cos(v*acos(-1)/180);}},
            {L"tg",[](double v){return tan(v*acos(-1)/180);}},{L"tan",[](double v){return tan(v*acos(-1)/180);}},{L"ln",log},{L"lg",log10}};
        for(auto& [name,f]:calls)if(size_t n=wcslen(name);!_wcsnicmp(p,name,n)){p+=n;sign=true;return f(power());}
        if(!_wcsnicmp(p,L"pi",2)){p+=2;return acos(-1);}
        if(!wcsncmp(p,L"пи",2)){p+=2;return acos(-1);}
        wstring n;
        while(iswdigit(*p)||*p==L'.'||*p==L','){if(*p!=L','||!grouping(p))n+=*p==L','?L'.':*p;p++;}
        if(n.empty()){bad=true;return 0;}
        wchar_t* end;double v=wcstod(n.c_str(),&end);if(*end)bad=true;
        return v;
    }
    double power(){double v=atom();if(take(L"^")){sign=true;v=pow(v,power());}return v;}
    double product(bool& share){
        double v=power();share=false;
        if(take(L"%")){v/=100;share=sign=true;}
        for(;;){
            if(take(L"*×·xXхХ")){sign=true;share=false;double r=power();if(take(L"%"))r/=100;v*=r;}
            else if(take(L"/÷:")){sign=true;share=false;double r=power();if(take(L"%"))r/=100;v/=r;}
            else return v;
        }
    }
    double sum(){
        bool share;double v=product(share);
        for(;;){
            bool minus;
            if(take(L"+"))minus=false;else if(take(L"-−"))minus=true;else return v;
            sign=true;double r=product(share);
            if(share)r*=v; // 200 + 10% is 220
            v+=minus?-r:r;
        }
    }
};
static optional<double> calculate(const wstring& text){
    Sum s{text.c_str()};
    if(none_of(text.begin(),text.end(),[](wchar_t ch){return iswdigit(ch);})&&!StrStrIW(text.c_str(),L"пи")&&!StrStrIW(text.c_str(),L"pi"))return {};
    double v=s.sum();s.take(L"=");s.gap();
    if(s.bad||*s.p||!s.sign||!isfinite(v))return {};
    return v;
}
// "1 234,5": a comma for the fraction and thin groups in long numbers.
static wstring neat(double v,int digits=10){
    wchar_t s[80];
    if(v&&(abs(v)>=1e15||abs(v)<1e-6)){swprintf(s,80,L"%.6g",v);wstring e=s;if(auto p=e.find(L'.');p!=wstring::npos&&!dotted())e[p]=L',';return e;}
    int whole=v?max(1,int(floor(log10(abs(v))))+1):1;
    swprintf(s,80,L"%.*f",clamp(digits-whole,0,8),v);
    wstring out=s;
    if(out.find(L'.')!=wstring::npos){while(out.back()==L'0')out.pop_back();if(out.back()==L'.')out.pop_back();}
    if(out==L"-0")out=L"0";
    size_t dot=min(out.find(L'.'),out.size()),from=out[0]==L'-';
    if(dot<out.size()&&!dotted())out[dot]=L',';
    if(dot-from>4)for(size_t i=dot;i>from+3;){i-=3;out.insert(i,1,dotted()?L',':L'\u00a0');}
    if(from)out[0]=L'−';
    return out;
}
struct Unit {
    const wchar_t* names; // a star: any ending
    int kind;double size,zero;
    const wchar_t* shown;const wchar_t* other; // other: what to turn into when the user does not say
};
static const Unit units[]={
    {L"мм|mm|毫米|миллиметр*",1,.001,0,ru(L"мм"),L"дюйм"},{L"см|cm|厘米|сантиметр*",1,.01,0,ru(L"см"),L"дюйм"},{L"км|km|кілометр*|公里|千米|kilometer*|километр*",1,1000,0,ru(L"км"),L"миля"},
    {L"м|m|meter*|米|метр*",1,1,0,ru(L"м"),L"фут"},{L"дюйм*|in|zoll|palec|palc*|英寸|inch*",1,.0254,0,ru(L"дюйм."),L"см"},{L"фут*|ft|foot|fuß|stop*|stôp|英尺|feet",1,.3048,0,ru(L"фут."),L"м"},
    {L"ярд*|yd|yard*|码",1,.9144,0,ru(L"ярд."),L"м"},{L"миля|мили|миль*|meile*|míľ*|英里|миль|милю|милях|mi|mile*",1,1609.344,0,ru(L"миль"),L"км"},
    {L"мг|mg|міліграм*|毫克|миллиграмм*",2,1e-6,0,ru(L"мг"),L"г"},{L"кг|kg|кілограм*|公斤|千克|килограмм*|кило",2,1,0,ru(L"кг"),L"фунт"},{L"г|гр|g|грам*|gram*|gramm*|克|грамм*",2,.001,0,ru(L"г"),L"унция"},
    {L"т|тонн*|t|tonne*|ton*|吨",2,1000,0,ru(L"т"),L"кг"},{L"фунт*|lb|pound*|pfund|libr*|libier|磅|lbs",2,.45359237,0,ru(L"фунт."),L"кг"},{L"унци*|oz|унці*|ounce*|unze*|unc*|盎司",2,.028349523125,0,ru(L"унц."),L"г"},
    {L"c|с|°c|°с|градус*|цельси*",3,1,0,L"°C",L"f"},{L"f|°f|ф|фаренгейт*",3,5./9,-160./9,L"°F",L"c"},{L"k|кельвин*",3,1,-273.15,L"K",L"c"},
    {L"мл|ml|мілілітр*|毫升|миллилитр*",4,.001,0,ru(L"мл"),L"л"},{L"л|l|літр*|liter*|升|литр*",4,1,0,ru(L"л"),L"галлон"},{L"галлон*|gal|галон*|gallon*|galón*|加仑",4,3.785411784,0,ru(L"галл."),L"л"},
    {L"км/ч|kmh|км/год|km/h",5,1/3.6,0,ru(L"км/ч"),L"м/с"},{L"м/с|m/s",5,1,0,ru(L"м/с"),L"км/ч"},{L"миль/ч|mph|миль/год",5,.44704,0,ru(L"миль/ч"),L"км/ч"},
    {L"б|байт*|b",6,1,0,ru(L"Б"),L"кб"},{L"кб|kb",6,1024,0,ru(L"КБ"),L"мб"},{L"мб|mb",6,1048576,0,ru(L"МБ"),L"гб"},{L"гб|gb",6,1073741824,0,ru(L"ГБ"),L"мб"},{L"тб|tb",6,1099511627776,0,ru(L"ТБ"),L"гб"},
    {L"сек|секунд*|с.|s|sek*|second*|秒|sec",7,1,0,ru(L"сек"),L"мин"},{L"мин|минут*|хв|хвилин*|minut*|分钟|分|min",7,60,0,ru(L"мин"),L"ч"},{L"ч|час*|год|годин*|stunde*|std|hour*|hod*|小时|h",7,3600,0,ru(L"ч"),L"мин"},{L"д|дн|день|дні|днів|tag|tage|tagen|day*|dní|dni|deň|天|дня|дней|днях",7,86400,0,ru(L"дн."),L"ч"},{L"недел*|тижд*|тижн*|woche*|week*|týžd*|周",7,604800,0,ru(L"нед."),L"дн"},
    {L"м2|м²|m2|m²|平方米|кв.м",8,1,0,ru(L"м²"),L"сотка"},{L"сотк*|соток|ar|ares|公亩",8,100,0,ru(L"сот."),L"м2"},{L"га|гектар*|ha|hektar*|hectare*|公顷",8,10000,0,ru(L"га"),L"сотка"},{L"акр*|acre*|akr*|英亩",8,4046.8564224,0,ru(L"акр."),L"га"}};
static bool nameFits(const wstring& word,const wchar_t* names){
    for(const wchar_t* p=names;*p;){
        size_t n=wcscspn(p,L"|");wstring one(p,n);p+=n+(p[n]==L'|');
        bool open=one.back()==L'*';if(open)one.pop_back();
        if(open?word.size()>=one.size()&&sameName(word.substr(0,one.size()),one):sameName(word,one))return true;
    }
    return false;
}
static const Unit* unitOf(const wstring& word){for(auto& u:units)if(nameFits(word,u.names))return &u;return nullptr;}
static string moneyOf(const wstring& word){
    static const pair<const char*,const wchar_t*> money[]={{"USD",L"доллар*|$|бакс*|долар*|dollar*|dolár*|美元"},{"EUR",L"евро|€|євро|euro*|eur|欧元"},{"RUB",L"руб*|₽|р|rubel|ruble*|rubľ*|卢布"},{"GBP",L"£|стерлинг*|英镑"},
        {"UAH",L"грн|гривн*|₴|hrywnja|hryvnia*|hrivn*|格里夫纳"},{"KZT",L"тенге|₸"},{"BYN",L"бел"},{"CNY",L"юан*|¥|yuan|元|人民币"},{"JPY",L"иен*|йен*|єн*|yen|jen*|日元"},{"TRY",L"лир*|₺"},{"PLN",L"злот*|zł|zloty*|zlot*"}};
    for(auto& [code,names]:money)if(nameFits(word,names))return code;
    if(word.size()!=3)return "";
    string code;for(wchar_t ch:word)if(iswalpha(ch)&&ch<128)code+=char(towupper(ch));
    return rates::perDollar.count(code)?code:"";
}
struct Answer {wstring title,note,copy;};
static optional<Answer> convertUnits(const wstring& text){
    const wchar_t* p=text.c_str();wchar_t* end;
    wstring number;while(iswdigit(*p)||*p==L'.'||*p==L','||*p==L' '||(number.empty()&&*p==L'-')){if(*p!=L' '&&(*p!=L','||!grouping(p)))number+=*p==L','?L'.':*p;p++;}
    if(number.empty()||!*p)return {};
    double v=wcstod(number.c_str(),&end);if(*end||end==number.c_str())return {};
    vector<wstring> words;
    for(wstring rest=p;!rest.empty();){
        auto from=rest.find_first_not_of(L" =");if(from==wstring::npos)break;
        auto to=min(rest.find_first_of(L" =",from),rest.size());words.push_back(rest.substr(from,to-from));rest=rest.substr(to);
    }
    if(words.size()>1)erase_if(words,[&](auto& w){return &w!=&words[0]&&(nameFits(w,L"в|во|to|у|на|nach|zu|do|na|v|到|换|等于")||(sameName(w,L"in")&&&w!=&words.back()));});
    if(words.empty()||words.size()>2)return {};
    if(auto a=unitOf(words[0])){
        auto b=words.size()>1?unitOf(words[1]):unitOf(a->other);
        if(b&&b->kind==a->kind){
            double r=(v*a->size+a->zero-b->zero)/b->size;
            return Answer{neat(r,7)+L" "+b->shown,neat(v)+L" "+a->shown,neat(r,7)};
        }
    }
    if(prefs.on[MoneyNet]||prefs.widgetOn[MoneyW]){
        string a=moneyOf(words[0]),b=words.size()>1?moneyOf(words[1]):a==rates::home()?"USD":rates::home();
        double r=a.empty()||b.empty()?NAN:rates::convert(v,a,b);
        if(isfinite(r)){
            auto wide=[](const string& s){return wstring(s.begin(),s.end());};
            r=round(r*100)/100;return Answer{neat(r,12)+L" "+wide(b),neat(v)+L" "+wide(a),neat(r,12)};
        }
    }
    return {};
}
// Things the program can do at once. The words after the name are other ways to ask for it.
enum Order {DoTheme=1,DoAwake,DoMute,DoClock,DoTimer,DoBin,DoLock,DoSleep,DoRestart,DoShutdown,DoCentre,DoCalendar,DoTodo,
    DoRoom,DoTwins,DoWidgets,DoSettings,DoDock,DoBar,DoWindows,DoKeep,DoBack,DoDim,DoShoot,DoPick,DoFilm,DoVoice,DoEvent,DoAlarms,DoEmoji,DoLook};
struct Command {int id;wchar_t glyph;const wchar_t* name;const wchar_t* words;};
static const vector<Command> commands={
    {DoTheme,0xe708,ru(L"Сменить тему"),ru(L"тёмная темная светлая ночь")},{DoAwake,0xec32,ru(L"Не давать ПК уснуть"),ru(L"не спать кофе экран")},
    {DoMute,0xe74f,ru(L"Выключить или вернуть звук"),ru(L"тишина без звука громкость")},{DoClock,0xe917,ru(L"Часы на весь экран"),ru(L"заставка")},
    {DoTimer,0xe916,ru(L"Поставить таймер"),ru(L"минут секундомер")},{DoBin,0xe74d,ru(L"Очистить корзину"),ru(L"удалить мусор")},
    {DoLock,0xe72e,ru(L"Заблокировать"),ru(L"блокировка экран win l")},{DoSleep,0xe708,ru(L"Спящий режим"),ru(L"сон спать")},
    {DoRestart,0xe777,ru(L"Перезагрузить"),ru(L"перезагрузка рестарт")},{DoShutdown,0xe7e8,ru(L"Выключить компьютер"),ru(L"завершить работу")},
    {DoCentre,0xe7f5,ru(L"Пункт управления"),ru(L"яркость громкость плитки")},{DoCalendar,0xe787,ru(L"Календарь на месяц"),ru(L"дата число")},
    {DoTodo,0xe73e,ru(L"Записать дело"),ru(L"задача список напомнить")},{DoRoom,0xeda2,ru(L"Что занимает место"),ru(L"диск размер папок память")},
    {DoTwins,0xe8c8,ru(L"Найти одинаковые файлы"),ru(L"дубликаты копии двойники")},{DoWidgets,0xe8a9,ru(L"Настроить виджеты"),ru(L"стол")},
    {DoShoot,0xe722,ru(L"Снимок экрана"),ru(L"скриншот стрелка спрятать текст с картинки распознать")},{DoPick,0xef3c,ru(L"Пипетка"),ru(L"цвет на экране код hex")},
    {DoFilm,0xe714,ru(L"Запись экрана"),ru(L"видео снять начать остановить")},{DoVoice,0xe720,ru(L"Диктофон"),ru(L"записать голос микрофон начать остановить")},
    {DoEvent,0xe787,ru(L"Новое событие"),ru(L"напоминание напомнить календарь встреча")},{DoAlarms,0xea8f,ru(L"Будильники"),ru(L"разбудить проснуться")},
    {DoEmoji,0xe76e,ru(L"Эмодзи"),ru(L"смайлик символ emoji")},{DoLook,0xe790,ru(L"Темы, живой фон и звуки"),ru(L"оформление игра сохранить настройки вернуть")},
    {DoWindows,0xe7c4,ru(L"Показать все окна"),ru(L"обзор программы")},{DoKeep,0xe74e,ru(L"Запомнить расстановку окон"),ru(L"сохранить места")},
    {DoBack,0xe7a7,ru(L"Вернуть расстановку окон"),ru(L"места восстановить")},{DoDim,0xe793,ru(L"Затемнять остальные окна"),ru(L"фокус сосредоточиться")},
    {DoDock,0xe90e,ru(L"Настроить док"),ru(L"значки")},{DoBar,0xe700,ru(L"Настроить панель"),ru(L"верх")},{DoSettings,0xe713,ru(L"Настройки MacDesktop"),ru(L"оформление параметры")}};
// The names of the user's files, read while the search is open and dropped with it.
struct FileIndex {
    struct Name {int folder;wstring name;bool directory;};
    struct Shared {mutex guard;vector<wstring> folders;vector<Name> names;atomic<unsigned> turn=0;bool ready=false;};
    shared_ptr<Shared> s=make_shared<Shared>();
    // shortcut: 60 000 names and 9 levels, use the Windows index when somebody has more
    static constexpr size_t most=60000;
    static void collect(shared_ptr<Shared> s,unsigned turn,vector<wstring> roots,HWND notify,UINT message){
        vector<wstring> folders;vector<Name> names;vector<pair<int,int>> next; // a folder and its depth
        for(auto& r:roots)if(!r.empty()&&find(folders.begin(),folders.end(),r)==folders.end()){folders.push_back(r);next.push_back({int(folders.size())-1,0});}
        for(size_t i=0;i<next.size()&&names.size()<most&&s->turn==turn;i++){
            auto [folder,depth]=next[i];WIN32_FIND_DATAW f{};
            HANDLE h=FindFirstFileExW((folders[folder]+L"\\*").c_str(),FindExInfoBasic,&f,FindExSearchNameMatch,nullptr,FIND_FIRST_EX_LARGE_FETCH);
            if(h==INVALID_HANDLE_VALUE)continue;
            do{
                if(f.cFileName[0]==L'.'||(f.dwFileAttributes&(FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_REPARSE_POINT)))continue;
                bool dir=f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY;
                wstring full=folders[folder]+L"\\"+f.cFileName;
                if(dir&&find(roots.begin(),roots.end(),full)!=roots.end())continue;
                names.push_back({folder,f.cFileName,dir});
                if(dir&&depth<9&&wcscmp(f.cFileName,L"node_modules")){folders.push_back(move(full));next.push_back({int(folders.size())-1,depth+1});}
            }while(FindNextFileW(h,&f)&&names.size()<most);
            FindClose(h);
        }
        {lock_guard lock(s->guard);if(s->turn!=turn)return;s->folders=move(folders);s->names=move(names);s->ready=true;}
        if(notify)PostMessageW(notify,message,0,0);
    }
    void start(vector<wstring> roots,HWND notify,UINT message){
        unsigned turn=++s->turn;
        if(!notify){collect(s,turn,move(roots),nullptr,0);return;}
        try{thread(collect,s,turn,move(roots),notify,message).detach();}catch(const system_error&){}
    }
    void stop(){++s->turn;lock_guard lock(s->guard);vector<wstring>().swap(s->folders);vector<Name>().swap(s->names);s->ready=false;}
    vector<pair<wstring,bool>> find_(const wstring& query,size_t limit)const{
        lock_guard lock(s->guard);vector<pair<wstring,bool>> begins,holds;
        for(auto& n:s->names){
            auto at=StrStrIW(n.name.c_str(),query.c_str());if(!at)continue;
            auto& list=at==n.name.c_str()?begins:holds;
            if(list.size()<limit)list.push_back({s->folders[n.folder]+L"\\"+n.name,n.directory});
            if(begins.size()>=limit)break;
        }
        for(auto& h:holds)if(begins.size()<limit)begins.push_back(h);
        return begins;
    }
};
static FileIndex fileIndex;
struct NoteText {wstring title,body;int index;};
static vector<NoteText> noteTexts; // filled while the search is open
struct Found {
    enum Kind {Copy,Program,Do,Path,Note,Web};
    Kind kind;wstring title,note,value;wchar_t glyph=0;int id=0;
};
static vector<Found> findAll(const wstring& query,bool deep){
    vector<Found> out;
    auto text=query;while(!text.empty()&&text.back()==L' ')text.pop_back();
    if(text.empty())return out;
    if(auto v=calculate(text))out.push_back({Found::Copy,neat(*v,12),ru(L"Enter: копировать"),neat(*v,12),0xe8ef});
    else if(auto a=convertUnits(text))out.push_back({Found::Copy,a->title,a->note,a->copy,0xe8ef});
    for(int start=1,n=0;start>=0;start--)for(auto& app:launcher.apps){
        auto at=StrStrIW(app.name.c_str(),text.c_str());
        if(at&&(at==app.name.c_str())==bool(start)&&n<5){out.push_back({Found::Program,app.name,ru(L"Программа"),app.id});n++;}
    }
    if(text.size()>1)for(auto& c:commands)if(StrStrIW(c.name,text.c_str())||StrStrIW(c.words,text.c_str()))
        out.push_back({Found::Do,c.name,ru(L"Команда"),L"",c.glyph,c.id});
    if(!deep)return out;
    if(text.size()>1){
        int n=0;
        for(auto& t:noteTexts)if(n<4&&(StrStrIW(t.title.c_str(),text.c_str())||StrStrIW(t.body.c_str(),text.c_str()))){
            out.push_back({Found::Note,t.title.empty()?ru(L"Без названия"):t.title,ru(L"Заметка"),L"",0xe70b,t.index});n++;}
        for(auto& [path,dir]:fileIndex.find_(text,12)){
            auto cut=path.rfind(L'\\');auto up=path.substr(0,cut);
            out.push_back({Found::Path,path.substr(cut+1),up.substr(up.rfind(L'\\')+1),path,wchar_t(dir?0xe8b7:0xe8a5)});
        }
    }
    out.push_back({Found::Web,ru(L"Искать в интернете: ")+text,ru(L"Браузер"),text,0xe774});
    return out;
}
static wstring webAddress(const wstring& text){
    char utf[1024]{};WideCharToMultiByte(CP_UTF8,0,text.c_str(),-1,utf,1023,nullptr,nullptr);
    wstring out=L"https://www.google.com/search?q=";
    for(unsigned char ch:string(utf)){wchar_t s[5];swprintf(s,5,L"%%%02X",ch);out+=s;}
    return out;
}