#ifndef MACDESKTOP_TEST_SANDBOX
#error Run through test-install.ps1 to use a disposable folder and the in-memory registry.
#endif
#include "common.h"
#include <cassert>
#include <filesystem>
#include <fstream>
namespace fs=std::filesystem;
static wstring runValue,shellValue;
static bool isShell(const wchar_t* name){return !wcscmp(name,L"Shell");}
static int warnings;
static LONG readRun(const wchar_t* name,wchar_t* data,DWORD* n){
    auto& value=isShell(name)?shellValue:runValue;
    if(value.empty())return ERROR_FILE_NOT_FOUND;
    if(*n<(value.size()+1)*2)return ERROR_MORE_DATA;
    wcscpy(data,value.c_str());return ERROR_SUCCESS;
}
#define RegGetValueW(key,path,name,flags,type,data,n) readRun(name,data,n)
#define RegSetKeyValueW(key,path,name,type,data,n) ((isShell(name)?shellValue:runValue)=data,ERROR_SUCCESS)
#define RegDeleteKeyValueW(key,path,name) ((isShell(name)?shellValue:runValue).clear(),ERROR_SUCCESS)
#define MessageBoxW(...) IDYES
#define ShellExecuteW(...) ((void)0)
#define warn(message) (++warnings)
#include "install.cpp"
static void put(const wstring& path,const char* data){
    ofstream f(fs::path(path),ios::binary|ios::trunc);
    f<<data;assert(f);
}
static void lockedAction(const wstring& locked,int action){
    auto h=CreateFileW(locked.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(h!=INVALID_HANDLE_VALUE);
    warnings=0;manage(action);CloseHandle(h);
    assert(warnings==1);
}
int main(){
    auto sandbox=fs::current_path().parent_path();
    assert(sandbox.filename().wstring().starts_with(L"test-"));
    root=(sandbox/L"data").wstring();assert(fs::is_empty(root));
    exe=root+L"\\portable";settle();assert(home==root);
    const auto prev=root+L"\\previous.exe",marker=root+L"\\installed-01";
    const wstring script=L"..\\Rescue\\rescue.bat";
    put(exe,"A");
    put(script,"untouched");
    manage(10);assert(!exists(app)&&contents(script,"untouched",9));
    for(auto legacy:{L"rescue01.txt",L"rescue02.txt",L"rescue03.txt",L"rescue04.txt"}){
        assert(CopyFileW(legacy,script.c_str(),FALSE));
        manage(10);assert(contents(app,"A",1)&&contents(guard,"A",1)&&!sameBuild(legacy,script));
    }
    assert(!exists(prev));
    runValue=L"unrelated";assert(startup()==-1&&!setStartup(true)&&!setStartup(false)&&runValue==L"unrelated");
    runValue.clear();assert(startup()==0&&setStartup(true)&&startup()==1&&setStartup(false)&&startup()==0);
    put(exe,"B");manage(10);manage(10);assert(contents(prev,"A",1));
    put(exe,"C");
    for(auto& target:{guard,prev,app}){
        lockedAction(target,10);assert(contents(app,"B",1)&&contents(guard,"B",1)&&contents(prev,"A",1));
    }
    manage(11);assert(contents(app,"A",1)&&contents(guard,"A",1)&&contents(prev,"B",1));
    assert(setStartup(true));
    for(auto& target:{guard,app,prev}){
        lockedAction(target,12);
        assert(contents(app,"A",1)&&contents(guard,"A",1)&&contents(prev,"B",1)&&startup()==1);
    }
    put(marker,"other");manage(12);assert(exists(app)&&exists(guard)&&startup()==1);
    put(marker,"0.1");manage(12);assert(!exists(app)&&!exists(guard)&&!exists(prev)&&startup()==0);
    // The installer: another folder, both ways to start, and back.
    const auto away=(sandbox/L"other place"/L"MacDesktop").wstring();
    put(exe,"D");
    assert(!install(L"relative",false).empty()&&!install(L"C:\\a,b\\MacDesktop",true).empty()&&home==root&&!exists(app));
    assert(install(root,false).empty()&&contents(app,"D",1)&&startup()==0&&!exists(root+L"\\folder.txt"));
    assert(install(away,true).empty()&&home==away&&contents(app,"D",1)&&contents(guard,"D",1)&&startup()==1&&earlyStart()==1);
    assert(shellValue==L"explorer.exe, \""+away+L"\\MacDesktopGuard.exe\" /auto"&&!exists(root+L"\\MacDesktop.exe")&&!exists(marker));
    home.clear();settle();assert(home==away);
    assert(setStartup(false)&&startup()==0&&shellValue.empty()&&runValue.empty());
    shellValue=L"other.exe";assert(!install(away,true).empty()&&shellValue==L"other.exe"&&setStartup(false)&&shellValue==L"other.exe");shellValue.clear();
    assert(install(away,true).empty()&&install(root,false).empty()&&home==root&&shellValue.empty()&&startup()==1&&!exists(root+L"\\folder.txt")&&!exists(away+L"\\MacDesktop.exe"));
    fs::create_directories(away);put(away+L"\\MacDesktop.exe","foreign");
    assert(!install(away,false).empty()&&home==root&&contents(away+L"\\MacDesktop.exe","foreign",7)&&startup()==1);
    // Met again by the installer: repair, update and removal.
    fs::remove_all(away);put(exe,"E");assert(install(away,true).empty()&&exists(away+L"\\previous.exe")==false);
    const auto kept=away+L"\\previous.exe";put(exe,"F");assert(install(away,true).empty()&&contents(kept,"E",1));
    put(app,"broken");DeleteFileW(guard.c_str());DeleteFileW((away+L"\\installed-01").c_str());
    assert(install(away,true,false).empty()&&contents(app,"F",1)&&contents(guard,"F",1)&&contents(kept,"E",1)&&earlyStart()==1); // a repair keeps the good old version
    // Files and the note about the folder are gone, only Windows remembers it.
    fs::remove_all(away);DeleteFileW((root+L"\\folder.txt").c_str());settle();assert(home==root&&startedFrom(true)==away&&startedFrom(false)==away);
    live(startedFrom(true));assert(install(home,true,false).empty()&&contents(app,"F",1)&&earlyStart()==1);settle();assert(home==away);
    // Our entries that point elsewhere are put right, a program with an unknown marker is not touched.
    shellValue=L"explorer.exe, \"X:\\old\\MacDesktopGuard.exe\" /auto";runValue=L"\"X:\\old\\MacDesktopGuard.exe\" /auto";
    assert(earlyStart()==-1&&install(away,true,false).empty()&&earlyStart()==1&&runValue==command());
    put(away+L"\\installed-01","other");assert(!uninstall().empty()&&exists(app)&&earlyStart()==1);put(away+L"\\installed-01","0.1");
    assert(uninstall().empty()&&!exists(app)&&!exists(guard)&&!exists(kept)&&shellValue.empty()&&runValue.empty());
    // Nothing but the entry is left, even the folder is gone; someone else's shell stays.
    fs::remove_all(away);shellValue=L"explorer.exe, "+command();assert(uninstall().empty()&&shellValue.empty());
    shellValue=L"explorer.exe, \"C:\\Other\\tool.exe\" /auto";const auto alien=shellValue;assert(startedFrom(true).empty()&&uninstall().empty()&&shellValue==alien);shellValue.clear();
    puts("PASS installer met again: repair, update, removal, lost files and stale entries");
    puts("PASS installer: folder, Winlogon with Explorer kept, moving, foreign files");
    puts("PASS rescue migration / unknown files / install / simulated startup / duplicate and locked updates / rollback / remove");
}
