param([string]$TestRoot='build')
$ErrorActionPreference='Stop'
$dir=Join-Path (Join-Path $PWD $TestRoot) ('test-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory "$dir\src","$dir\Rescue","$dir\data","$dir\assets" | Out-Null
Copy-Item .\assets\* "$dir\assets"
Copy-Item .\src\rescue01.txt,.\src\rescue02.txt,.\src\rescue03.txt,.\src\rescue04.txt,.\src\resources.rc,.\src\test.cpp,.\src\common.h,.\src\lang.h,.\src\version.h "$dir\src"
Copy-Item .\Rescue\rescue.bat "$dir\Rescue"
$source=[IO.File]::ReadAllText("$pwd\src\install.cpp").Replace('C:\\Rescue','..\\Rescue')
if($source.Contains('C:\\Rescue')){throw 'unsafe path'}
[IO.File]::WriteAllText("$dir\src\install.cpp",$source)
[IO.File]::WriteAllText("$dir\src\words.h",[IO.File]::ReadAllText("$pwd\src\words.h").Replace('C:\\Rescue','..\\Rescue'))
Push-Location "$dir\src"
try {
 windres resources.rc -O coff -o res.o
 if($LASTEXITCODE){throw 'resource failure'}
 g++ -DUNICODE -DRUSSIAN_TEST -DMACDESKTOP_TEST_SANDBOX -std=c++20 test.cpp res.o -o test.exe -lshell32 -ladvapi32
 if($LASTEXITCODE){throw 'compile failure'}
 .\test.exe
 if($LASTEXITCODE){throw 'test failure'}
} finally { Pop-Location }
