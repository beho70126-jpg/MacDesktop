param([switch]$Video)
$ErrorActionPreference='Stop'
New-Item -Force -ItemType Directory build | Out-Null
Push-Location src
try {
 windres resources.rc -O coff -o ../build/test-motion.o
 if($LASTEXITCODE){throw 'resource failure'}
 g++ -DUNICODE -DRUSSIAN_TEST -std=c++20 -O2 -static motion-test.cpp install.cpp ../build/test-motion.o -o ../build/motion-test.exe -ld2d1 -ldwrite -lwindowscodecs -lshlwapi -lwinhttp -lshell32 -lole32 -lshcore -luuid -lgdi32 -ladvapi32 -lmsimg32 -liphlpapi -lpdh -lbcrypt -lversion -lmfuuid -lwinmm -lwlanapi -lbthprops -ldxva2 -ldwmapi
 if($LASTEXITCODE){throw 'compile failure'}
} finally {Pop-Location}
.\build\motion-test.exe
if($LASTEXITCODE){throw 'test failure'}
if($Video){
 if($PSVersionTable.PSVersion -lt [Version]'7.4'){throw 'Video export needs PowerShell 7.4+'}
 New-Item -Force -ItemType Directory previews | Out-Null
 .\build\motion-test.exe --video | ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt bgra -video_size 1920x1080 -framerate 60 -i pipe:0 -an -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p -movflags +faststart previews\motion.mp4
 if($LASTEXITCODE){throw 'encoding failure'}
}
