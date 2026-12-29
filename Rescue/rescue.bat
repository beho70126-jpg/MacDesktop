@echo off
setlocal
rem MacDesktop safe stop. Each step runs even when an earlier step failed.
set "failed=0"
set "ps=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
if not exist "%LOCALAPPDATA%\MacDesktop\" goto signal
echo stop>"%LOCALAPPDATA%\MacDesktop\STOP"
if errorlevel 1 set "failed=1"
:signal
"%ps%" -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; try{$stop=[Threading.EventWaitHandle]::OpenExisting('Local\MacDesktop.Stop.01'); [void]$stop.Set(); $stop.Dispose()}catch [Threading.WaitHandleCannotBeOpenedException]{}; $k='HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'; $v=(Get-ItemProperty -LiteralPath $k -Name MacDesktop -ErrorAction SilentlyContinue).MacDesktop; $d=$env:LOCALAPPDATA+'\MacDesktop'; if(Test-Path -LiteralPath ($d+'\folder.txt')){$d=(Get-Content -LiteralPath ($d+'\folder.txt') -Raw -Encoding Unicode).Trim()}; if ($v -ceq ([char]34+$d+'\MacDesktopGuard.exe'+[char]34+' /auto')) {Remove-ItemProperty -LiteralPath $k -Name MacDesktop}; $k='HKCU:\Software\Microsoft\Windows NT\CurrentVersion\Winlogon'; $v=(Get-ItemProperty -LiteralPath $k -Name Shell -ErrorAction SilentlyContinue).Shell; if ($v -like 'explorer.exe,*\MacDesktopGuard.exe*') {Remove-ItemProperty -LiteralPath $k -Name Shell}"
if errorlevel 1 set "failed=1"
rem Stop only processes from the installed paths in the current session.
"%ps%" -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; Start-Sleep 2; $d=$env:LOCALAPPDATA+'\MacDesktop'; if(Test-Path -LiteralPath ($d+'\folder.txt')){$d=(Get-Content -LiteralPath ($d+'\folder.txt') -Raw -Encoding Unicode).Trim()}; Get-Process MacDesktop,MacDesktopGuard -ErrorAction SilentlyContinue | Where-Object { $_.SessionId -eq (Get-Process -Id $PID).SessionId -and $_.Path -in @(($d+'\MacDesktop.exe'), ($d+'\MacDesktopGuard.exe')) } | Stop-Process -Force; exit 0"
if errorlevel 1 set "failed=1"
rem Return only a taskbar hidden by MacDesktop, even if the data folder is gone.
"%ps%" -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $pin='[DllImport('+[char]34+'user32.dll'+[char]34+', CharSet=CharSet.Unicode)]public static extern '; Add-Type -Name Tray -Namespace Rescue -MemberDefinition ($pin+'IntPtr FindWindowEx(IntPtr p,IntPtr after,string c,string t);'+$pin+'IntPtr GetProp(IntPtr h,string key);'+$pin+'bool ShowWindowAsync(IntPtr h,int cmd);'+$pin+'bool IsWindowVisible(IntPtr h);'+$pin+'IntPtr RemoveProp(IntPtr h,string key);'); $key='MacDesktop.RestoreTray.02'; $z=[IntPtr]::Zero; $bad=0; foreach($c in 'Shell_TrayWnd','Shell_SecondaryTrayWnd'){$h=$z; while(($h=[Rescue.Tray]::FindWindowEx($z,$h,$c,[NullString]::Value)) -ne $z){if([Rescue.Tray]::GetProp($h,$key) -ne $z){[void][Rescue.Tray]::ShowWindowAsync($h,4); Start-Sleep -Milliseconds 300; if([Rescue.Tray]::IsWindowVisible($h)){[void][Rescue.Tray]::RemoveProp($h,$key)}else{$bad=1}}}}; exit $bad"
if errorlevel 1 set "failed=1"
if "%failed%"=="1" goto fail
echo Stop requested. Windows Explorer was left running.
exit /b 0
:fail
echo Some steps failed. Check the taskbar and MacDesktop in Task Manager.
pause
exit /b 1
