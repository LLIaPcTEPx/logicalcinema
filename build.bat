@echo off
setlocal
if "%~1"=="" goto auto
if /i "%~1"=="msvc" goto msvc
if /i "%~1"=="mingw" goto mingw
echo Неизвестный вариант: %~1. Используй: build.bat msvc  или  build.bat mingw
exit /b 1

:auto
where cl >nul 2>nul
if not errorlevel 1 goto msvc
where g++ >nul 2>nul
if not errorlevel 1 goto mingw
echo Не нашёл ни cl.exe, ни g++. Поставь MinGW-w64 или открой "x64 Native Tools Command Prompt".
exit /b 1

:msvc
if not exist bin mkdir bin
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /W3 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG /Fobin\ /Fe:bin\LogicSandbox.exe ^
   src\core.cpp src\sim.cpp src\json.cpp src\project.cpp src\app.cpp src\appdraw.cpp src\win32_main.cpp ^
   /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib gdiplus.lib comdlg32.lib ole32.lib
if errorlevel 1 exit /b 1
echo Собрано: bin\LogicSandbox.exe
exit /b 0

:mingw
if not exist bin mkdir bin
g++ -std=c++17 -O2 -mwindows -static -o bin\LogicSandbox.exe ^
    src\core.cpp src\sim.cpp src\json.cpp src\project.cpp src\app.cpp src\appdraw.cpp src\win32_main.cpp ^
    -lgdiplus -lgdi32 -luser32 -lcomdlg32
if errorlevel 1 exit /b 1
echo Собрано: bin\LogicSandbox.exe
exit /b 0
