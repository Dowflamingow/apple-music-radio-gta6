@echo off
rem Builds apple-radio.asi (VISE plugin). Needs Visual Studio 2022 Build Tools + Windows SDK.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /std:c++20 /EHsc /O2 /MT /W3 /utf-8 /I include /Fo:build\ /Fe:build\apple-radio.asi /LD src\apple_radio.cpp src\music_ui.cpp ^
   /link windowsapp.lib shell32.lib xinput.lib ole32.lib oleaut32.lib user32.lib /DLL
