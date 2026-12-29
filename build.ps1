$ErrorActionPreference='Stop'
New-Item -Force -ItemType Directory build | Out-Null
Push-Location src
try {
 windres resources.rc -O coff -o ../build/res.o
 if($LASTEXITCODE){throw 'resources'}
 g++ -std=c++20 -O2 -Wall -municode -mwindows -static guard.cpp install.cpp transport.cpp ui.cpp ../build/res.o -o ../build/MacDesktop.exe -ld2d1 -ldwrite -lwindowscodecs -lshlwapi -lwinhttp -ldwmapi -lwtsapi32 -ldbghelp -lshell32 -lole32 -luuid -lgdi32 -ladvapi32 -lmsimg32 -liphlpapi -lpdh -lbcrypt -lversion -lmfuuid -lwinmm -lwlanapi -lbthprops -ldxva2 -lruntimeobject -lshcore -lcomdlg32 -lpowrprof
 if($LASTEXITCODE){throw 'compile'}
} finally { Pop-Location }
