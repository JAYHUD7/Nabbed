@echo off
rem Runs the plain logic tests with Visual Studio's compiler. GitHub runs the same ones with g++.
for /f "delims=" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -prerelease -products * -property installationPath') do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.." & if not exist out\test mkdir out\test
for %%t in (logic scan ask tracks craft) do cl /nologo /std:c++17 /utf-8 /EHsc /O2 /w /I. /FI dev\msvc.h tests\%%t.cpp /Foout\test\%%t.obj /Feout\test\%%t.exe && out\test\%%t.exe
