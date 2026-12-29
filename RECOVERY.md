# Getting the usual Windows back

If you turn on the Winlogon mode, save this page on your phone first.

In that mode Explorer stays first in the startup list, so if MacDesktop is missing or broken, the usual desktop opens. Start with the first way and go on only if it did not help.

1. Hold Ctrl+Alt+Shift+W for three seconds. MacDesktop closes and removes itself from startup.

2. Hold Shift while you sign in to Windows. MacDesktop will not start this time. It does not start in Safe Mode either.

3. Press Ctrl+Shift+Esc, choose "Run new task" and enter:

   ```
   C:\Rescue\rescue.bat
   ```

4. In the same place enter `cmd`, run these two commands and restart the computer:

   ```
   reg delete "HKCU\Software\Microsoft\Windows NT\CurrentVersion\Winlogon" /v Shell /f
   reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v MacDesktop /f
   ```

   Only your personal setting is deleted. The common Windows setting stays: `explorer.exe`.

5. If you cannot sign in at all, hold Shift on the sign-in screen and choose Restart. Then go to Troubleshoot, Advanced options, Command Prompt. If the drive is encrypted, Windows asks for the BitLocker key, which is kept in your Microsoft account.

   Find the drive with Windows, it is not always C:

   ```
   dir C:\Users
   dir D:\Users
   ```

   Use your drive letter and the name of your user folder:

   ```
   reg load HKLM\Repair "C:\Users\NAME\NTUSER.DAT"
   reg delete "HKLM\Repair\Software\Microsoft\Windows NT\CurrentVersion\Winlogon" /v Shell /f
   reg delete "HKLM\Repair\Software\Microsoft\Windows\CurrentVersion\Run" /v MacDesktop /f
   reg unload HKLM\Repair
   ```

   The Repair key is temporary, the last command removes it. Restart the computer.

If a command says that the value was not found, it is already gone.