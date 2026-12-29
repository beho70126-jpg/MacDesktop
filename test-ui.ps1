$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
New-Item -Force -ItemType Directory build | Out-Null
Push-Location src
try {
 windres resources.rc -O coff -o ../build/ui-test.o
 if($LASTEXITCODE){throw 'resource failure'}
 g++ -std=c++20 -DUNICODE -DRUSSIAN_TEST -static ui-test.cpp ../build/ui-test.o -o ../build/ui-test.exe -ld2d1 -ldwrite -lwindowscodecs -lshlwapi -lwinhttp -ldwmapi -lwtsapi32 -ldbghelp -lshell32 -lole32 -luuid -lgdi32 -ladvapi32 -lmsimg32 -liphlpapi -lpdh -lbcrypt -lversion -lmfuuid -lwinmm -lwlanapi -lbthprops -ldxva2 -lshcore -lcomdlg32 -lpowrprof
 if($LASTEXITCODE){throw 'compile failure'}
} finally {Pop-Location}
Push-Location build
try {
 .\ui-test.exe
 if($LASTEXITCODE){throw 'test failure'}
} finally {Pop-Location}
