#include "common.h"
static wstring command(){return L"\""+guard+L"\" /auto";}
// Winlogon starts everything in this list. Explorer stays the first in it, so Windows works without us.
static constexpr auto shellKey=L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon";
static wstring shellCommand(){return L"explorer.exe, "+command();}
int earlyStart(){
 wchar_t buf[32768]{}; DWORD n=sizeof buf;
 LONG r=RegGetValueW(HKEY_CURRENT_USER,shellKey,L"Shell",RRF_RT_REG_SZ,nullptr,buf,&n);
 if(r==ERROR_FILE_NOT_FOUND)return 0;
 return r==ERROR_SUCCESS&&shellCommand()==buf?1:-1;
}
// The folder our own start entry points to, even when the program is no longer there. Someone else's entry gives nothing.
wstring startedFrom(bool early){
 static const wstring head=L"explorer.exe, ",tail=L"\\MacDesktopGuard.exe\" /auto";
 wchar_t buf[32768]{}; DWORD n=sizeof buf;
 if(RegGetValueW(HKEY_CURRENT_USER,early?shellKey:runKey,early?L"Shell":L"MacDesktop",RRF_RT_REG_SZ,nullptr,buf,&n)!=ERROR_SUCCESS)return L"";
 wstring s=buf;
 if(early){if(!s.starts_with(head))return L"";s.erase(0,head.size());}
 if(s.size()<tail.size()+4||s[0]!=L'"'||!s.ends_with(tail))return L"";
 s=s.substr(1,s.size()-1-tail.size());return s.find_first_of(L"\",")==wstring::npos?s:L"";
}
// Removes our start entries: all of them, or only those whose program is gone.
static bool forget(bool all){
 for(bool early:{true,false}){
 auto from=startedFrom(early);
 if(!from.empty()&&(all||!exists(from+L"\\MacDesktopGuard.exe"))&&
    RegDeleteKeyValueW(HKEY_CURRENT_USER,early?shellKey:runKey,early?L"Shell":L"MacDesktop")!=ERROR_SUCCESS)return false;}
 return true;
}
int startup(){
 if(earlyStart()==1)return 1;
 wchar_t buf[32768]{}; DWORD n=sizeof buf;
 LONG r=RegGetValueW(HKEY_CURRENT_USER,runKey,L"MacDesktop",RRF_RT_REG_SZ,nullptr,buf,&n);
 if(r==ERROR_FILE_NOT_FOUND)return 0;
 return r==ERROR_SUCCESS&&command()==buf?1:-1;
}
static bool save(const wstring& path,const void* data,DWORD n){
 HANDLE h=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(h==INVALID_HANDLE_VALUE)return false;
 DWORD done=0;bool ok=WriteFile(h,data,n,&done,nullptr)&&done==n&&FlushFileBuffers(h);
 CloseHandle(h);if(!ok)DeleteFileW(path.c_str());return ok;
}
// What the registry held before the first change, for a double click.
static bool keepBackup(const wstring& dest,const wchar_t* key,const wchar_t* name){
 const wstring backup=L"\ufeffWindows Registry Editor Version 5.00\r\n\r\n[HKEY_CURRENT_USER\\"+wstring(key)+L"]\r\n\""+name+L"\"=-\r\n";
 if(!exists(dest))return save(dest,backup.data(),DWORD(backup.size()*2));
 auto f=_wfopen(dest.c_str(),L"rb");if(!f)return false;
 wstring check(backup.size()+1,0);size_t n=fread(check.data(),1,check.size()*2,f);fclose(f);
 return n==backup.size()*2&&check.substr(0,backup.size())==backup;
}
static bool dropEarly(){return earlyStart()!=1||RegDeleteKeyValueW(HKEY_CURRENT_USER,shellKey,L"Shell")==ERROR_SUCCESS;}
bool setStartup(bool on){
 if(!on&&!dropEarly())return false;
 int old=startup(); if(old<0)return false;
 if(old==int(on))return true;
 if(!on)return RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"MacDesktop")==ERROR_SUCCESS;
 if(!exists(guard)||!exists(app))return false;
 if(!keepBackup(L"C:\\Rescue\\restore.reg",runKey,L"MacDesktop"))return false;
 auto s=command();
 return RegSetKeyValueW(HKEY_CURRENT_USER,runKey,L"MacDesktop",REG_SZ,s.c_str(),DWORD((s.size()+1)*2))==ERROR_SUCCESS;
}
// The ordinary start stays as well: if this Windows ignores the list, the program still opens, only later.
static bool startEarly(){
 if(earlyStart()<0||!setStartup(true)||!keepBackup(L"C:\\Rescue\\restore-shell.reg",shellKey,L"Shell"))return false;
 auto s=shellCommand();
 return RegSetKeyValueW(HKEY_CURRENT_USER,shellKey,L"Shell",REG_SZ,s.c_str(),DWORD((s.size()+1)*2))==ERROR_SUCCESS;
}
static bool contents(const wstring& path,const void* data,size_t length){
    if(!data||!length)return false;
    auto f=_wfopen(path.c_str(),L"rb");
    if(!f)return false;
    vector<char> buf(length+1);
    bool same=fread(buf.data(),1,buf.size(),f)==length&&!ferror(f)&&!memcmp(buf.data(),data,length);
    fclose(f);return same;
}
bool sameBuild(const wstring& a,const wstring& b){
    auto first=_wfopen(a.c_str(),L"rb");if(!first)return false;
    auto second=_wfopen(b.c_str(),L"rb");if(!second){fclose(first);return false;}
    bool equal=true;
    char x[16384],y[16384];
    for(;;){
        size_t n=fread(x,1,sizeof x,first);
        if(n!=fread(y,1,sizeof y,second)||ferror(first)||ferror(second)||memcmp(x,y,n)){equal=false;break;}
        if(!n)break;
    }
    fclose(first);fclose(second);return equal;
}
static bool replaceFile(const wstring& from,const wstring& to){
    return MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
static bool rescue(){
 CreateDirectoryW(L"C:\\Rescue",nullptr);
 auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(1),RT_RCDATA);
 if(!res)return false;
 auto p=LockResource(LoadResource(nullptr,res));DWORD n=SizeofResource(nullptr,res);
 if(!p||!n)return false;
 wstring bat=L"C:\\Rescue\\rescue.bat";
 if(!exists(bat))return save(bat,p,n);
 if(contents(bat,p,n))return true;
 for(int id:{4,5,7,8}){
    auto previous=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!previous||!contents(bat,LockResource(LoadResource(nullptr,previous)),SizeofResource(nullptr,previous)))continue;
    auto updated=bat+L"."+to_wstring(GetCurrentProcessId())+L".new";
    if(!save(updated,p,n))return false;
    if(replaceFile(updated,bat))return true;
    DeleteFileW(updated.c_str());return false;
 }
 return false;
}
// Stage both binaries before replacing either. Keep emergency backups if
// restoring a locked file fails. Never reuse another process's temp file.
struct StagedFile {
    wstring path;
    bool owned=false;
    bool copy(const wstring& src){return owned=CopyFileW(src.c_str(),path.c_str(),TRUE)!=0;}
    bool publish(const wstring& target){
        if(!owned||!replaceFile(path,target))return false;
        owned=false;return true;
    }
    bool restore(const wstring& target){
        if(!owned)return DeleteFileW(target.c_str())!=0;
        if(publish(target))return true;
        owned=false;return false; // preserve recovery file on disk
    }
    ~StagedFile(){if(owned)DeleteFileW(path.c_str());}
};
static bool update(const wstring& source,const wstring& prev,bool keep){
    auto prefix=home+L"\\maintenance-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64());
    StagedFile fresh{prefix+L"-app.tmp"},watcher{prefix+L"-guard.tmp"};
    StagedFile old{prefix+L"-old-app.tmp"},oldGuard{prefix+L"-old-guard.tmp"};
    bool hadApp=exists(app),hadGuard=exists(guard);
    bool duplicate=hadApp&&sameBuild(source,app);
    if(duplicate&&hadGuard&&sameBuild(app,guard))return true;
    if(!fresh.copy(source)||!watcher.copy(fresh.path)||(hadApp&&!old.copy(app))||
       (hadGuard&&!oldGuard.copy(guard))||!fresh.publish(app))return false;
    bool updatedGuard=watcher.publish(guard);
    if(updatedGuard&&(!hadApp||duplicate||!keep||old.publish(prev)))return true;
    bool recovered=old.restore(app);
    if(updatedGuard&&!oldGuard.restore(guard))recovered=false;
    if(!recovered)warn(ru(L"Не удалось восстановить все файлы. Резервные копии maintenance-*-old-*.tmp оставлены в папке программы."));
    return false;
}
static bool removable(const wstring& path){
    DWORD attributes=GetFileAttributesW(path.c_str());
    if(attributes==INVALID_FILE_ATTRIBUTES)return GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND;
    if(attributes&(FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))return false;
    HANDLE h=CreateFileW(path.c_str(),DELETE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                         nullptr,OPEN_EXISTING,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    CloseHandle(h);return true;
}
// Puts the files into home. Returns what went wrong, or nothing. keep: the replaced version becomes the previous one.
static const wchar_t* place(const wstring& source,const wstring& prev,const wstring& marker,bool keep=true){
 if(!rescue())return ru(L"Проверьте доступ к C:\\Rescue. Чужой rescue.bat не перезаписывается.");
 bool first=!exists(marker);
 if(first&&!save(marker,"0.1",3))return ru(L"Нет доступа к папке установки.");
 if(update(source,prev,keep))return nullptr;
 if(first&&!exists(app)&&!exists(guard))DeleteFileW(marker.c_str());
 return ru(L"Установка не завершена. Проверьте доступ к файлам и свободное место.");
}
static bool foreign(const wstring& prev,const wstring& marker){
 // A lost marker is forgiven when Windows itself starts us from this folder.
 if(!exists(marker))for(bool early:{true,false})if(!_wcsicmp(startedFrom(early).c_str(),home.c_str()))return false;
 return (exists(marker)||exists(app)||exists(guard)||exists(prev))&&!contents(marker,"0.1",3);
}
// For the installer: copies the program into the folder and chooses how it starts. The old copy goes away last.
// A repair is the same with keep off: a broken copy must not become the previous version.
wstring install(const wstring& folder,bool early,bool keep){
 wchar_t disk[]{folder.size()>3?folder[0]:L'?',L':',L'\\',0};
 if(folder.size()<4||folder.size()>200||folder[1]!=L':'||folder[2]!=L'\\'||GetDriveTypeW(disk)!=DRIVE_FIXED)return ru(L"Выберите папку на внутреннем диске.");
 if(folder.find(L',')!=wstring::npos)return ru(L"В пути к папке не должно быть запятой.");
 if(earlyStart()<0&&startedFrom(true).empty()&&early)return ru(L"В Winlogon уже записана другая программа. Выберите обычный режим.");
 const auto was=home,oldApp=app,oldGuard=guard;
 const bool started=!startedFrom(true).empty()||!startedFrom(false).empty(),moved=_wcsicmp(folder.c_str(),was.c_str())!=0;
 int made=SHCreateDirectoryExW(nullptr,folder.c_str(),nullptr);
 if(made!=ERROR_SUCCESS&&made!=ERROR_ALREADY_EXISTS&&made!=ERROR_FILE_EXISTS)return ru(L"Не удалось создать папку. Выберите другую.");
 live(folder);
 const auto prev=home+L"\\previous.exe",marker=home+L"\\installed-01",note=root+L"\\folder.txt";
 if(foreign(prev,marker)){live(was);return ru(L"В этой папке лежат чужие файлы. Выберите другую.");}
 if(auto problem=place(exe,prev,marker,keep)){live(was);return problem;}
 live(was);
 if(!forget(true))return ru(L"Не удалось изменить автозапуск.");
 bool noted=_wcsicmp(folder.c_str(),root.c_str())?false:DeleteFileW(note.c_str())||GetLastError()==ERROR_FILE_NOT_FOUND;
 if(!noted&&_wcsicmp(folder.c_str(),root.c_str())){
 auto fresh=note+L".new";DeleteFileW(fresh.c_str());
 noted=save(fresh,folder.data(),DWORD(folder.size()*2))&&replaceFile(fresh,note);}
 if(!noted){if(started)setStartup(true);return ru(L"Не удалось запомнить новую папку.");}
 if(moved&&contents(was+L"\\installed-01","0.1",3))for(auto& path:{oldGuard,oldApp,was+L"\\previous.exe",was+L"\\installed-01"})DeleteFileW(path.c_str());
 live(folder);
 if(early?!startEarly():started&&!setStartup(true))return ru(L"Программа установлена, но автозапуск включить не удалось. Проверьте папку C:\\Rescue.");
 return L"";
}
// Takes the program and its start entries away. Returns what went wrong, or nothing. Settings and notes stay.
wstring uninstall(){
 if(installed())return ru(L"Закройте приложение и откройте переносную сборку для обслуживания.");
 const auto prev=home+L"\\previous.exe",marker=home+L"\\installed-01";
 if(foreign(prev,marker))return ru(L"В папке есть файлы неизвестной установки. Операция отменена.");
 for(const auto& path:{guard,app,prev,marker})if(!removable(path))return ru(L"Файл установки занят или защищён. Удаление отменено.");
 if(startup()==1&&!setStartup(false))return ru(L"Не удалось отключить автозапуск.");
 bool ok=true;
 for(auto path:{guard,app,prev})if(exists(path)&&!DeleteFileW(path.c_str()))ok=false;
 if(ok&&exists(marker)&&!DeleteFileW(marker.c_str()))ok=false;
 if(!ok)return ru(L"Часть файлов не удалось удалить.");
 return forget(false)?L"":ru(L"Не удалось отключить автозапуск.");
}
void manage(int id){
 if(installed()){warn(ru(L"Закройте приложение и откройте переносную сборку для обслуживания."));return;}
 auto prev=home+L"\\previous.exe";
 auto marker=home+L"\\installed-01";
 if(foreign(prev,marker)){
 warn(ru(L"В папке есть файлы неизвестной установки. Операция отменена."));return;}
 if(id==12){
 if(MessageBoxW(nullptr,ru(L"Удалить установленные файлы и отключить автозапуск? Данные и копии останутся."),L"MacDesktop",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
 const auto problem=uninstall();
 warn(problem.empty()?ru(L"Установленная версия удалена. Переносная копия ещё работает."):problem.c_str());return;
 }
 if(id==11&&!exists(prev)){warn(ru(L"Предыдущей версии пока нет."));return;}
 if(auto problem=place(id==11?prev:exe,prev,marker)){warn(problem);return;}
 MessageBoxW(nullptr,(ru(L"Готово. Закройте переносную версию. Установленная копия находится в папке ")+home).c_str(),L"MacDesktop",MB_OK);
 ShellExecuteW(nullptr,L"open",home.c_str(),nullptr,nullptr,SW_SHOW);
}
