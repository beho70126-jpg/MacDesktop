#pragma once

#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wtsapi32.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <algorithm>
#include <string>
#include <vector>
#include <cstdio>
#include <initializer_list>
using namespace std;
#include "lang.h"
#include "version.h"
inline constexpr auto version=L"" APP_VERSION;
inline wstring exe,root,home,app,guard,stopFile,logs,ini;
inline HANDLE stopEvent;
inline constexpr auto cls=L"MacDesktop.UI.01";
inline constexpr auto runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline bool exists(const wstring& s){return GetFileAttributesW(s.c_str())!=INVALID_FILE_ATTRIBUTES;}
inline bool installed(){return exe==app||exe==guard;}
// root keeps the settings and notes. The program itself lives in home, which the installer may move.
inline void live(const wstring& to){home=to;app=home+L"\\MacDesktop.exe";guard=home+L"\\MacDesktopGuard.exe";}
inline void settle(){
 wstring to=root;
 if(auto f=_wfopen((root+L"\\folder.txt").c_str(),L"rb")){
 wchar_t b[1024]{};size_t n=fread(b,2,1023,f);fclose(f);
 if(n>3&&b[1]==L':'&&b[2]==L'\\')to=b;}
 live(to);
}
inline void init(){
 wchar_t b[32768]; GetModuleFileNameW(nullptr,b,32768);exe=b;
 if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,b)))ExitProcess(1);
 root=wstring(b)+L"\\MacDesktop"; CreateDirectoryW(root.c_str(),nullptr);
 settle();
 logs=root+L"\\logs";CreateDirectoryW(logs.c_str(),nullptr);
 ini=root+L"\\settings.ini";stopFile=root+L"\\STOP";
 stopEvent=CreateEventW(nullptr,TRUE,FALSE,L"Local\\MacDesktop.Stop.01");
 if(!stopEvent)ExitProcess(2);
}
inline void logEvent(const char* action,DWORD code=0){
 SYSTEMTIME t;GetLocalTime(&t);
 auto file=[](int i){return logs+L"\\"+to_wstring(i)+L".log";};
 for(int i=9;i>0;i--)MoveFileExW(file(i-1).c_str(),file(i).c_str(),MOVEFILE_REPLACE_EXISTING);
 if(auto f=_wfopen(file(0).c_str(),L"wb")){
 fprintf(f,"%04d-%02d-%02d %02d:%02d:%02d %ls guard %s code=%lu\n",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,version,action,code);fclose(f);}
}
inline HANDLE launch(wstring path,wstring args){
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION p{};
 auto cmd=L"\""+path+L"\" "+args;
 if(!CreateProcessW(path.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&p))return nullptr;
 CloseHandle(p.hThread);return p.hProcess;
}
inline void (*warning)(const wchar_t*)=nullptr; // the interface shows warnings in its own style
inline DWORD windowsBuild(){
 static const DWORD n=[]{OSVERSIONINFOW v{sizeof(v)};auto lib=GetModuleHandleW(L"ntdll.dll");
  auto ask=lib?reinterpret_cast<LONG(WINAPI*)(OSVERSIONINFOW*)>(reinterpret_cast<void*>(GetProcAddress(lib,"RtlGetVersion"))):nullptr;
  return ask&&!ask(&v)?v.dwBuildNumber:0;}();return n;
}
inline void warn(const wchar_t* s){if(warning)warning(s);else MessageBoxW(nullptr,s,L"MacDesktop",MB_OK|MB_ICONWARNING|MB_TOPMOST);}
int startup();
bool setStartup(bool);
void manage(int);
int earlyStart();
wstring startedFrom(bool early);
bool sameBuild(const wstring&,const wstring&);
wstring install(const wstring&,bool early,bool keep=true);
wstring uninstall();
int setupWindow(bool only);
inline constexpr DWORD reopenCode=77; // the interface asks for a new start
inline bool setLanguage(int l){
 language()=l;return WritePrivateProfileStringW(L"Dock",L"Language",langCodes[l],ini.c_str());
}
int supervise(bool);
int ui(DWORD,const wchar_t* place);
