$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
 New-Item -Force -ItemType Directory build | Out-Null
 Push-Location src
 try {
  windres resources.rc -O coff -o ../build/windows-test.o
  if($LASTEXITCODE){throw 'resource failure'}
  g++ -std=c++20 -DUNICODE -DRUSSIAN_TEST -static windows-test.cpp ../build/windows-test.o -o ../build/windows-test.exe -ld2d1 -ldwrite -lwindowscodecs -lshlwapi -lwinhttp -ldwmapi -lwtsapi32 -ldbghelp -lshell32 -lole32 -luuid -lgdi32 -ladvapi32 -lmsimg32 -liphlpapi -lpdh -lbcrypt -lversion -lmfuuid -lwinmm -lwlanapi -lbthprops -ldxva2 -lshcore -lcomdlg32 -lpowrprof
  if($LASTEXITCODE){throw 'compile failure'}
 } finally {Pop-Location}
 .\build\windows-test.exe
 if($LASTEXITCODE){throw 'window test failed'}
} finally {Pop-Location}
