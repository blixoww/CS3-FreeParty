@echo off
rem Offline tests, mod DLL, then dist\CS3FreeParty-Setup.exe, the only file a Windows player needs.
setlocal
cd /d "%~dp0"
set "CXX=tools\llvm-mingw\bin\x86_64-w64-mingw32-clang++.exe"
if not exist "%CXX%" (
  echo Toolchain introuvable : %CXX%
  echo Decompresse llvm-mingw ^(ucrt, x86_64^) dans tools\llvm-mingw. Voir README.md.
  exit /b 1
)
if not exist dist mkdir dist
set "FLAGS=-std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -Wno-missing-field-initializers -static -s"
rem Every file of src, so that a new one is never forgotten.
setlocal enabledelayedexpansion
set "MOD_SRC="
for %%f in (src\*.cpp) do set "MOD_SRC=!MOD_SRC! %%f"

echo [1/3] Tests (sans lancer le jeu)
"%CXX%" %FLAGS% -Isrc tests\tests.cpp src\rules.cpp src\config.cpp src\patch.cpp src\log.cpp src\game.cpp src\aniscript.cpp src\hiteffect.cpp src\enemies_data.cpp -o dist\tests.exe -luser32
if errorlevel 1 exit /b 1
dist\tests.exe
if errorlevel 1 (
  echo ECHEC des tests : le mod n'est pas compile.
  exit /b 1
)

echo [2/3] Mod (xinput9_1_0.dll)
"%CXX%" %FLAGS% -shared -Wl,--kill-at %MOD_SRC% -o dist\xinput9_1_0.dll -luser32 -lgdi32 -lkernel32
if errorlevel 1 exit /b 1

echo [3/3] Installateur (CS3FreeParty-Setup.exe)
if not exist build mkdir build
echo IDI_APP ICON "assets/custom.ico"> build\icon.rc
"tools\llvm-mingw\bin\x86_64-w64-mingw32-windres.exe" -I installer -I build -i installer\installer.rc -o build\installer_res.o
if errorlevel 1 exit /b 1
"%CXX%" -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -static -s ^
  -municode -mwindows installer\installer.cpp build\installer_res.o -o dist\CS3FreeParty-Setup.exe ^
  -lole32 -lshell32 -lcomctl32 -ladvapi32 -luuid -lgdi32 -lmsimg32 -ldwmapi -luser32
if errorlevel 1 exit /b 1
tar --format=ustar -cf build\extra.tar cs4 images
if errorlevel 1 exit /b 1
copy /b /y dist\CS3FreeParty-Setup.exe+build\extra.tar dist\CS3FreeParty-Setup.exe >nul
if errorlevel 1 exit /b 1
powershell.exe -NoProfile -NonInteractive -Command "Compress-Archive -Path 'dist\CS3FreeParty-Setup.exe','installer\CS3FreeParty.sh' -DestinationPath 'dist\CS3FreeParty-Linux.zip' -Force"
if errorlevel 1 exit /b 1
echo OK : dist\CS3FreeParty-Setup.exe
echo OK : dist\CS3FreeParty-Linux.zip
