@echo off
rem Runs the plain logic tests with Visual Studio's compiler. GitHub runs the same ones with g++.
for /f "delims=" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -prerelease -products * -property installationPath') do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.." & if not exist out\dev mkdir out\dev
for %%t in (logic scan) do cl /nologo /std:c++17 /utf-8 /EHsc /O2 /w /I. /FI dev\msvc.h tests\%%t.cpp /Foout\dev\t_%%t.obj /Feout\dev\t_%%t.exe && out\dev\t_%%t.exe
