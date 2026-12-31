@echo off
rem Compila OverlordMOH de 64 bits con Visual Studio 2022. Uso: compilar.bat
setlocal
cd /d "%~dp0"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do set VS=%%i
if not defined VS echo No se encontro Visual Studio 2022 & exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
set PATH=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%
cmake -S . -B compilacion -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DUSE_PREGENERATED_PARSER=ON -DOPENAL_INCLUDE_DIR="%~dp0code/thirdparty/openal-soft-1.24.3/include" -DOPENAL_LIBRARY=OpenAL64.lib || exit /b 1
cmake --build compilacion --parallel 5 --target openmohaa cgame fgame
exit /b %errorlevel%
