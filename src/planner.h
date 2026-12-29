#pragma once
// Tasks, events, alarms and the date being waited for. One small UTF-8 file, one line for each.
struct Moment {
    int year=0,month=0,day=0,hour=-1,minute=0; // hour -1: the whole day
    bool operator==(const Moment&)const=default;
    auto operator<=>(const Moment&)const=default;
    static Moment of(const SYSTEMTIME& t){return {t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute};}
    // Minutes since 1601, good for comparing and adding.
    LONGLONG stamp()const{
        SYSTEMTIME t{WORD(year),WORD(month),0,WORD(day),WORD(max(0,hour)),WORD(minute),0,0};FILETIME f{};
        SystemTimeToFileTime(&t,&f);return (LONGLONG(f.dwHighDateTime)<<32|f.dwLowDateTime)/600000000;
    }
    static Moment at(LONGLONG minutes){
        LONGLONG n=minutes*600000000;FILETIME f{DWORD(n),DWORD(n>>32)};SYSTEMTIME t{};FileTimeToSystemTime(&f,&t);return of(t);
    }
    int daysFrom(const Moment& other)const{
        Moment a=*this,b=other;a.hour=b.hour=a.minute=b.minute=0;return int((a.stamp()-b.stamp())/1440);
    }
    bool valid()const{
        return year>=1700&&year<=2999&&month>=1&&month<=12&&day>=1&&day<=monthDays(year,month)&&hour>=-1&&hour<24&&minute>=0&&minute<60;
    }
    wstring time()const{return hour<0?L"":two(hour)+L":"+two(minute);}
};
struct Planner {
    struct Todo {wstring text;bool done=false;};
    struct Event {Moment when;wstring text;bool told=false;};
    struct Alarm {int hour=7,minute=0,days=127;bool on=true;wstring text;}; // a bit for each day from Monday
    vector<Todo> todos;
    vector<Event> events;
    vector<Alarm> alarms;
    wstring waitName=ru(L"Новый год");
    Moment wait{0,1,1};          // year 0: every year
    static wstring path(){return root+L"\\planner.txt";}
    static wstring line(wstring s){for(auto& ch:s)if(ch<32)ch=L' ';return s.substr(0,300);}
    void load(){
        todos.clear();events.clear();alarms.clear();
        auto f=_wfopen(path().c_str(),L"rt, ccs=UTF-8");if(!f)return;
        wchar_t buf[1200];
        while(fgetws(buf,1200,f)&&todos.size()+events.size()+alarms.size()<2000){
            buf[wcscspn(buf,L"\r\n")]=0;
            auto tail=wcsrchr(buf,L'\t');if(!tail||!tail[1])continue;
            wstring text=tail+1;int a=0,b=0,c=0,d=0,e=0,g=0;
            if(swscanf(buf,L"todo\t%d\t",&a)==1)todos.push_back({text,a==1});
            else if(swscanf(buf,L"event\t%d\t%d\t%d\t%d\t%d\t%d\t",&a,&b,&c,&d,&e,&g)==6){
                Event event{{a,b,c,d,e},text,g==1};if(event.when.valid())events.push_back(event);
            }else if(swscanf(buf,L"alarm\t%d\t%d\t%d\t%d\t",&a,&b,&c,&d)==4&&a>=0&&a<24&&b>=0&&b<60)alarms.push_back({a,b,c&127,d==1,text});
            else if(swscanf(buf,L"wait\t%d\t%d\t%d\t",&a,&b,&c)==3&&Moment{a?a:2024,b,c}.valid()){wait={a,b,c};waitName=follow(text,L"Новый год");}
        }
        fclose(f);sort();
    }
    void sort(){stable_sort(events.begin(),events.end(),[](auto& a,auto& b){return a.when<b.when;});}
    bool save()const{
        wstring tmp=path()+L".tmp";auto f=_wfopen(tmp.c_str(),L"wt, ccs=UTF-8");if(!f)return false;
        bool ok=true;auto put=[&](const wstring& s){ok=fputws((s+L"\n").c_str(),f)>=0&&ok;};
        auto n=[](int v){return L"\t"+to_wstring(v);};
        put(L"wait"+n(wait.year)+n(wait.month)+n(wait.day)+L"\t"+line(waitName));
        for(auto& t:todos)put(L"todo"+n(t.done)+L"\t"+line(t.text));
        for(auto& e:events)put(L"event"+n(e.when.year)+n(e.when.month)+n(e.when.day)+n(e.when.hour)+n(e.when.minute)+n(e.told)+L"\t"+line(e.text));
        for(auto& a:alarms)put(L"alarm"+n(a.hour)+n(a.minute)+n(a.days)+n(a.on)+L"\t"+line(a.text));
        ok=fclose(f)==0&&ok;
        ok=ok&&MoveFileExW(tmp.c_str(),path().c_str(),MOVEFILE_REPLACE_EXISTING);screen::tell(screen::Plans);return ok;
    }
    int left()const{return int(count_if(todos.begin(),todos.end(),[](auto& t){return !t.done;}));}
    Moment nextWait(const Moment& now)const{
        Moment m=wait;if(m.year)return m;
        m.year=now.year;if(m.daysFrom(now)<0)m.year++;
        while(!m.valid()&&m.year<now.year+9)m.year++; // the 29th of February
        return m;
    }
};
static Planner planner;
static wstring plural(int n,const wchar_t* one,const wchar_t* few,const wchar_t* many){
    n=abs(n);
    if(language()==De||language()==En)return n==1?one:many;
    if(language()==Sk)return n==1?one:n>1&&n<5?few:many;
    n%=100;int d=n%10;return n>10&&n<20?many:d==1?one:d>1&&d<5?few:many;
}
// The words of dates in each language. A list is divided by "|", a unit is known by its beginning.
struct DateWords {
    const wchar_t *in,*one,*units[4],*day[3],*week[7],*small,*workdays,*weekend,*daily;
};
static const DateWords& dateWords(){
    static const DateWords all[]={
        {L"через",L"",{L"мин",L"час",L"дн|ден",L"недел"},{L"сегодня",L"завтра",L"послезавтра"},
         {L"понедельник",L"вторник",L"среду|среда",L"четверг",L"пятницу|пятница",L"субботу|суббота",L"воскресенье"},L"в|во",L"будн",L"выходн",L"кажд"},
        {L"через|за",L"",{L"хв",L"год",L"дн|ден",L"тиж"},{L"сьогодні",L"завтра",L"післязавтра"},
         {L"понеділок",L"вівторок",L"середу|середа",L"четвер",L"п'ятницю|п'ятниця|п’ятницю|п’ятниця",L"суботу|субота",L"неділю|неділя"},L"в|у|о|об",L"будн",L"вихідн",L"щод|кожн"},
        {L"in",L"einer|einem",{L"min",L"stund|std",L"tag",L"woche"},{L"heute",L"morgen",L"übermorgen"},
         {L"montag",L"dienstag",L"mittwoch",L"donnerstag",L"freitag",L"samstag|sonnabend",L"sonntag"},L"um|am",L"werktag",L"wochenend",L"täglich|jeden"},
        {L"in",L"a|an|one",{L"min",L"hour|hr",L"day",L"week"},{L"today",L"tomorrow",L"overmorrow"},
         {L"monday",L"tuesday",L"wednesday",L"thursday",L"friday",L"saturday",L"sunday"},L"at|on",L"weekday",L"weekend",L"every|daily"},
        {L"o",L"jednu|jeden",{L"min",L"hod",L"dn|deň|dni|dní",L"týž"},{L"dnes",L"zajtra",L"pozajtra"},
         {L"pondelok",L"utorok",L"stredu|streda",L"štvrtok",L"piatok",L"sobotu|sobota",L"nedeľu|nedeľa"},L"v|vo|o",L"pracovn",L"víkend",L"denn|každ"},
        {L"过",L"",{L"分",L"小时|个小时|钟头",L"天",L"周|星期|个星期"},{L"今天",L"明天",L"后天"},
         {L"周一|星期一",L"周二|星期二",L"周三|星期三",L"周四|星期四",L"周五|星期五",L"周六|星期六",L"周日|星期日|星期天"},L"在",L"工作日",L"周末",L"每天"}};
    return all[language()];
}
template<class F>static bool anyOf(const wchar_t* list,F test){
    for(auto p=list;*p;){size_t n=wcscspn(p,L"|");if(test(wstring(p,n)))return true;p+=n+(p[n]==L'|');}
    return false;
}
static bool isOne(const wstring& w,const wchar_t* list){return anyOf(list,[&](const wstring& s){return sameName(w,s);});}
static bool holds(const wstring& text,const wchar_t* list){return anyOf(list,[&](const wstring& s){return StrStrIW(text.c_str(),s.c_str())!=nullptr;});}
static vector<wstring> split(wstring input){
    if(language()==Zh){
        // Chinese has no spaces: "明天9:00开会", "20分钟后喝茶".
        auto& t=dateWords();
        for(auto unit:t.units)anyOf(unit,[&](const wstring& u){
            size_t at=input.find(u),end=at==wstring::npos?at:input.find(L'后',at);
            if(end==wstring::npos||end-at>3)return false;
            size_t from=at;while(from&&(iswdigit(input[from-1])||input[from-1]==L' '))from--;
            if(from==at)return false;
            input=input.substr(0,from)+L" 过 "+input.substr(from,at-from)+L" "+u+L" "+input.substr(end+1);return true;
        });
        auto apart=[&](const wstring& w){if(size_t at=input.find(w);at!=wstring::npos){input.insert(at+w.size(),1,L' ');input.insert(at,1,L' ');return true;}return false;};
        for(auto list:t.day)if(anyOf(list,apart))break;
        for(auto list:t.week)if(anyOf(list,apart))break;
        for(size_t i=1;i<input.size();i++)if(iswdigit(input[i-1])&&input[i]>0x2e80&&!wcschr(L"年月日分小天周星个钟",input[i]))input.insert(i,1,L' ');
    }
    vector<wstring> words;
    for(size_t i=0;i<input.size();){
        size_t from=input.find_first_not_of(L" \t",i);if(from==wstring::npos)break;
        i=min(input.find_first_of(L" \t",from),input.size());words.push_back(input.substr(from,i-from));
    }
    return words;
}
// Minutes in a word such as "минут" or "hours", or 0.
static int unitMinutes(wstring w){
    CharLowerBuffW(w.data(),DWORD(w.size()));static constexpr int size[]={1,60,1440,10080};
    for(int i=0;i<4;i++)if(anyOf(dateWords().units[i],[&](const wstring& s){return w.starts_with(s);}))return size[i];
    return 0;
}
// "через 20 минут", "in an hour": the minutes, and where the words end.
static int offsetAt(const vector<wstring>& words,size_t i,size_t& last){
    auto& t=dateWords();if(!isOne(words[i],t.in)||i+1>=words.size())return 0;
    int n=_wtoi(words[i+1].c_str());size_t unit=i+2;
    if(!n){n=1;unit=isOne(words[i+1],t.one)?i+2:i+1;}
    if(n<0||n>=100000||unit>=words.size())return 0;
    int k=unitMinutes(words[unit]);if(k)last=unit;
    return n*k;
}
// "9:00", and in English also "9:00 pm" and "9pm".
static bool clockAt(const vector<wstring>& words,size_t i,int& hour,int& minute,size_t& last){
    int a=0,b=0;wchar_t rest[8]{};last=i;
    int got=swscanf(words[i].c_str(),L"%d:%2d%7ls",&a,&b,rest);bool colon=got>=2;
    if(!colon){if(language()!=En)return false;b=0;rest[0]=0;got=swscanf(words[i].c_str(),L"%d%7ls",&a,rest);if(got<1)return false;}
    if(language()==En&&!*rest&&i+1<words.size()&&isOne(words[i+1],L"am|pm")){wcscpy(rest,words[i+1].c_str());last=i+1;}
    if(*rest){
        if(language()!=En||!isOne(rest,L"am|pm")||a<1||a>12)return false;
        a=a%12+(towlower(rest[0])==L'p'?12:0);
    }else if(!colon)return false;
    if(a<0||a>23||b<0||b>59)return false;
    hour=a;minute=b;return true;
}
// The year is 0 when it was not named.
static bool dateAt(const wstring& w,int& day,int& month,int& year){
    int a=0,b=0,c=0;wchar_t rest=0;const wchar_t* s=w.c_str();year=0;
    auto full=[&](int d,int m,int y){day=d;month=m;year=y<100?2000+y:y;return true;};
    if(swscanf(s,L"%d.%d.%d%lc",&a,&b,&c,&rest)==3)return full(a,b,c);
    if(swscanf(s,L"%d.%d%lc",&a,&b,&rest)==2||(language()!=Ru&&language()!=En&&swscanf(s,L"%d.%d%lc%lc",&a,&b,&rest,&rest)==3&&rest==L'.')){day=a;month=b;return true;}
    if(language()==En||language()==Zh){
        if(swscanf(s,L"%d/%d/%d%lc",&a,&b,&c,&rest)==3)return a>31?full(c,b,a):full(b,a,c);
        if(swscanf(s,L"%d/%d%lc",&a,&b,&rest)==2){day=b;month=a;return true;}
        if(swscanf(s,L"%d年%d月%d%lc%lc",&a,&b,&c,&rest,&rest)==4)return full(c,b,a);
        if(swscanf(s,L"%d月%d%lc%lc",&a,&b,&rest,&rest)==3&&(rest==L'日'||rest==L'号')){day=b;month=a;return true;}
    }
    return false;
}
static bool saysToday(const wstring& input){
    auto words=split(input);size_t last;
    for(size_t i=0;i<words.size();i++){if(offsetAt(words,i,last))return true;for(auto d:dateWords().day)if(isOne(words[i],d))return true;}
    return false;
}
static int alarmDays(const wstring& text){
    auto& t=dateWords();return holds(text,t.workdays)?31:holds(text,t.weekend)?96:holds(text,t.daily)?127:0;
}
// Understands "завтра 9:00 Врач", "31.12 22:00 Праздник", "через 20 минут чай" and "15:30 Позвонить".
// Whatever is not a date or a time becomes the text. A time that has passed today means tomorrow.
static bool readWhen(const wstring& input,const Moment& now,Moment& when,wstring& text){
    auto words=split(input);auto& t=dateWords();
    when=now;when.hour=-1;when.minute=0;text.clear();
    bool day=false,hour=false,after=false;
    auto take=[&](const Moment& m){when.year=m.year;when.month=m.month;when.day=m.day;day=true;};
    // "в 9:00": the small word belongs to the time.
    auto trim=[&]{
        size_t cut=text.rfind(L' ');auto tail=text.substr(cut==wstring::npos?0:cut+1);
        if(isOne(tail,t.small))text.resize(cut==wstring::npos?0:cut);
    };
    for(size_t i=0;i<words.size();i++){
        auto& w=words[i];int a=0,b=0,c=0;size_t last=i;
        if(!hour)if(int n=offsetAt(words,i,last)){
            when=Moment::at(now.stamp()+n);
            if(n>=1440&&n%1440==0){when.hour=-1;when.minute=0;}else hour=true;
            day=after=true;i=last;continue;
        }
        int named=-1;
        if(!day){
            for(int d=0;d<3;d++)if(isOne(w,t.day[d]))named=d;
            for(int d=0;d<7;d++)if(isOne(w,t.week[d]))named=(d-weekday(now.year,now.month,now.day)+6)%7+1;
        }
        if(named>=0){take(Moment::at(now.stamp()+1440*named));trim();continue;}
        if(!day&&dateAt(w,a,b,c)){
            Moment m=when;m.day=a;m.month=b;m.year=c?c:now.year;
            if(!c&&m.month>=1&&m.month<=12&&m.valid()&&m.daysFrom(now)<0)m.year++;
            if(m.valid()){take(m);trim();continue;}
        }
        if(!hour&&clockAt(words,i,a,b,last)){when.hour=a;when.minute=b;hour=true;i=last;trim();continue;}
        text+=(text.empty()?L"":L" ")+w;
    }
    if(hour&&!day&&!after&&when<=now){
        auto then=Moment::at(when.stamp()+1440);when=then;
    }
    if(!text.empty())CharUpperBuffW(text.data(),1);
    return day||hour;
}
