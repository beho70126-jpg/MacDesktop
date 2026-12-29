#include "common.h"
#include "shell.h"
#include <dbghelp.h>
static bool paused,recovering;
static ULONGLONG lastOk;
static LRESULT CALLBACK watch(HWND w,UINT m,WPARAM a,LPARAM b){
 if(m==WM_WTSSESSION_CHANGE){
 if(a==WTS_SESSION_LOCK||a==WTS_CONSOLE_DISCONNECT)paused=true;
 if(a==WTS_SESSION_UNLOCK||a==WTS_CONSOLE_CONNECT){paused=false;lastOk=GetTickCount64();}
 }
 if(m==WM_POWERBROADCAST){lastOk=GetTickCount64();return TRUE;}
 if(m==WM_ENDSESSION&&a)SetEvent(stopEvent);
 return DefWindowProcW(w,m,a,b);
}
static void dump(HANDLE p){
 auto file=logs+L"\\hang.dmp";
 HANDLE f=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,0,nullptr);
 if(f==INVALID_HANDLE_VALUE)return;
 MiniDumpWriteDump(p,GetProcessId(p),f,MiniDumpFilterMemory,nullptr,nullptr,nullptr);CloseHandle(f);
}
static bool down(int key){return GetAsyncKeyState(key)&0x8000;}
int supervise(bool automatic){
 HANDLE mutex=CreateMutexW(nullptr,TRUE,L"Local\\MacDesktop.Guard.01");
 if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){if(HWND w=automatic?nullptr:FindWindowW(cls,nullptr))PostMessageW(w,WM_APP+2,0,0);return 0;}
 if(automatic&&(down(VK_SHIFT)||startup()!=1))return 0;
 if(automatic||recovering){
    if(exists(stopFile)||WaitForSingleObject(stopEvent,0)==WAIT_OBJECT_0)return 0;
 }else{
    // Only a deliberate manual launch can clear a rescue request.
    if(exists(stopFile)&&!DeleteFileW(stopFile.c_str())){warn(ru(L"Не удалось сбросить аварийную остановку."));return 1;}
    ResetEvent(stopEvent);
 }
 WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=watch;wc.lpszClassName=L"MacDesktop.Watch";
 RegisterClassW(&wc);HWND w=CreateWindowW(wc.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,wc.hInstance,nullptr);
 if(!w||!RegisterHotKey(w,1,MOD_ALT|MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT,'W')){
 warn(ru(L"Не удалось назначить Ctrl+Alt+Shift+W. Освободите сочетание и повторите запуск."));return 1;}
 WTSRegisterSessionNotification(w,NOTIFY_FOR_THIS_SESSION);
 // Winlogon starts us together with Explorer: its taskbar must be there first.
 if(automatic)for(int i=0;i<300&&!explorerTray()&&WaitForSingleObject(stopEvent,100)==WAIT_TIMEOUT;i++);
    if(!automatic&&!recovering&&chosenLanguage()<0){
        // The first launch asks for the language. A process of its own keeps this one small.
        if(HANDLE p=launch(installed()?app:exe,L"/language")){
            HANDLE events[]={stopEvent,p};
            if(WaitForMultipleObjects(2,events,FALSE,INFINITE)==WAIT_OBJECT_0)TerminateProcess(p,0);
            CloseHandle(p);
        }
        if(int l=chosenLanguage();l>=0)language()=l;
    }
 vector<ULONGLONG> failures;
 ULONGLONG pressed=0;
 while(true){
 if(exists(stopFile)||WaitForSingleObject(stopEvent,0)==WAIT_OBJECT_0)break;
 HANDLE p=launch(installed()?app:exe,L"/ui "+to_wstring(GetCurrentProcessId()));
 if(!p){logEvent("launch",GetLastError());warn(ru(L"Запуск дока не удался."));return 1;}
 lastOk=GetTickCount64();bool hung=false,stop=false;
 while(true){
 HANDLE events[]={stopEvent,p};
 auto result=MsgWaitForMultipleObjects(2,events,FALSE,pressed?50:500,QS_ALLINPUT);
 MSG msg;
 while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
 if(msg.message==WM_HOTKEY&&!pressed)pressed=GetTickCount64();
 DispatchMessageW(&msg);}
 auto now=GetTickCount64();
 if(pressed&&!(down(VK_CONTROL)&&down(VK_SHIFT)&&down(VK_MENU)&&down('W')))pressed=0;
 if((pressed&&now-pressed>=3000)||exists(stopFile)){
 if(startup()==1&&!setStartup(false))logEvent("autostart removal failed");
 SetEvent(stopEvent);}
 if(WaitForSingleObject(stopEvent,0)==WAIT_OBJECT_0){stop=true;break;}
 if(result==WAIT_OBJECT_0+1)break;
 if(paused){lastOk=now;continue;}
 HWND dock=FindWindowW(cls,nullptr);DWORD pid=0;if(dock)GetWindowThreadProcessId(dock,&pid);
 if(pid==GetProcessId(p)&&SendMessageTimeoutW(dock,WM_APP+3,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,100,nullptr))lastOk=now;
 if(now-lastOk>=10000){hung=true;break;}
 }
 taskbar(false);
 if(stop||hung){
 if(hung)dump(p);
 if(WaitForSingleObject(p,stop?800:0)==WAIT_TIMEOUT)TerminateProcess(p,2);
 WaitForSingleObject(p,2000);}
 taskbar(false);
 DWORD code=0;GetExitCodeProcess(p,&code);CloseHandle(p);
 if(stop)break;
 if(!hung&&code==reopenCode){if(int l=chosenLanguage();l>=0)language()=l;continue;}
 logEvent(hung?"UI hang":"UI exit",code);
 auto now=GetTickCount64();erase_if(failures,[now](auto t){return now-t>300000;});failures.push_back(now);
 if(failures.size()>=3){
 if(startup()==1&&!setStartup(false))logEvent("autostart removal failed");
 if(auto f=_wfopen(stopFile.c_str(),L"wb"))fclose(f);
 UnregisterHotKey(w,1);
 warn(ru(L"Три сбоя за пять минут. MacDesktop остановлен. Следующий запуск вручную."));break;}
 if(WaitForSingleObject(stopEvent,500)==WAIT_OBJECT_0||exists(stopFile))break;
 }
 return 0;
}
int exportPreviews();
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 // ShellExecute appends a space, which would turn "/preview " into a normal launch.
 for(auto n=wcslen(args);n&&args[n-1]==L' ';)args[--n]=0;
 if(!wcsncmp(args,L"/preview",8))return exportPreviews();
 if(GetSystemMetrics(SM_CLEANBOOT))return 0;
 init();
 // The installer is this same file under the name MacDesktop-Setup.exe.
 auto file=exe.substr(exe.rfind(L'\\')+1);CharLowerW(file.data());
 if(!wcscmp(args,L"/setup")||(!*args&&file.find(L"setup")!=wstring::npos))return setupWindow(false);
 if(!wcscmp(args,L"/language"))return setupWindow(true);
 recovering=!wcscmp(args,L"/recover");
 if(wcsncmp(args,L"/ui ",4)==0){wchar_t* place=nullptr;auto pid=wcstoul(args+4,&place,10);return ui(pid,place);}
 if(exe==app&&exists(guard)){
    auto mode=recovering?L"/recover":!wcscmp(args,L"/auto")?L"/auto":L"";
    if(auto h=launch(guard,mode)){CloseHandle(h);return 0;}
    return 1;
 }
 return supervise(wcscmp(args,L"/auto")==0);
}
