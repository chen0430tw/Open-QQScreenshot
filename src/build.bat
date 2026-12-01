@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set SRC=%~dp0
set BIN=%~dp0..\BinRelease-x64
pushd "%SRC%"
cl /nologo /utf-8 /O2 /W4 /MT /LD opencam.c /link /DEF:opencam.def /OUT:"%BIN%\OpenCa.dll" user32.lib || goto :fail
del /q opencam.obj opencam.exp opencam.lib "%BIN%\OpenCa.exp" "%BIN%\OpenCa.lib" 2>nul
py -3.13 patch_exe.py "%BIN%\QQScreenshot.exe" "%BIN%\OpenQQScreenshot.exe" || goto :fail
popd
echo BUILD OK
exit /b 0
:fail
popd
echo BUILD FAILED
exit /b 1
