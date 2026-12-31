@echo off
rem Local test build with Visual Studio. Output: out\dev\Nabbed.exe. Usage: dev\build.bat [names to rebuild, default all]
setlocal
cd /d "%~dp0.."
if not defined VSCMD_VER for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist out\dev mkdir out\dev
if not exist out\com.nabbed.clips.streamDeckPlugin echo dev> out\com.nabbed.clips.streamDeckPlugin
rem Needs Git for Windows, CMake and Ninja the first time
"%ProgramFiles%\Git\bin\bash.exe" rtc/get.sh out/rtc-msvc || exit /b 1
set N=%*
if "%N%"=="" set N=engine media ui library ocr feeds setup phone store share talk ai
set S=
for %%f in (%N%) do call set S=%%S%% %%f.cpp
cl /nologo /c /MP /std:c++17 /O1 /EHsc /utf-8 /W1 /DUNICODE /DNOMINMAX /wd4005 /DNABBED_DEVBUILD /DRTC_STATIC /Iout\rtc-src\ldc\include /Iout\rtc-src\mbed\include /FI dev\msvc.h /Foout\dev\ %S% || exit /b 1
rc /nologo /fo out\dev\app.res app.rc || exit /b 1
link /nologo /SUBSYSTEM:WINDOWS /OUT:out\dev\Nabbed.exe out\dev\*.obj out\dev\app.res d3d11.lib dxgi.lib mfplat.lib mfreadwrite.lib mfuuid.lib mf.lib ole32.lib oleaut32.lib shell32.lib shlwapi.lib user32.lib gdi32.lib advapi32.lib version.lib d2d1.lib dwrite.lib dwmapi.lib windowscodecs.lib uuid.lib ksuser.lib msimg32.lib comdlg32.lib avrt.lib winhttp.lib ws2_32.lib bcrypt.lib winmm.lib out\rtc-msvc\lib\*.lib ws2_32.lib iphlpapi.lib crypt32.lib || exit /b 1
echo BUILD OK
