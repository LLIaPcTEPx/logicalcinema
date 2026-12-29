@echo off
chcp 65001 >nul
setlocal
cd /d "%~dp0"
title Logic Sandbox — сборка
echo.
echo === Logic Sandbox: сборка exe ===
echo.

set "MODE=%~1"
if "%MODE%"=="" goto auto
if /i "%MODE%"=="msvc" goto msvc
if /i "%MODE%"=="mingw" goto mingw
echo Неизвестный вариант "%MODE%". Бывает: build.bat msvc   или   build.bat mingw
goto fail

:auto
where cl >nul 2>nul
if not errorlevel 1 goto msvc
where g++ >nul 2>nul
if not errorlevel 1 goto mingw
echo Не нашёл ни cl.exe (MSVC), ни g++ (MinGW-w64).
goto fail

:msvc
echo Собираю через MSVC (cl.exe)...
if not exist bin mkdir bin
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /W3 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG /Fobin\ /Fe:bin\LogicSandbox.exe src\core.cpp src\sim.cpp src\json.cpp src\project.cpp src\app.cpp src\appdraw.cpp src\win32_main.cpp /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib gdiplus.lib comdlg32.lib ole32.lib
if errorlevel 1 goto fail
goto ok

:mingw
echo Собираю через MinGW-w64 (g++)...
if not exist bin mkdir bin
g++ -std=c++17 -O2 -mwindows -static -o bin\LogicSandbox.exe src\core.cpp src\sim.cpp src\json.cpp src\project.cpp src\app.cpp src\appdraw.cpp src\win32_main.cpp -lgdiplus -lgdi32 -luser32 -lcomdlg32
if errorlevel 1 goto fail
goto ok

:ok
echo.
echo Готово. Файл: bin\LogicSandbox.exe
echo Запускать можно прямо отсюда, ничего устанавливать не надо.
goto end

:fail
echo.
echo ---
echo Сборка не вышла. Что делать:
echo  1. Если компилятора нет: поставь MinGW-w64 (winlibs.com) и добавь его bin в PATH,
echo     либо установи Visual Studio Build Tools с "Разработка классических приложений на C++"
echo     и запускай из "x64 Native Tools Command Prompt".
echo  2. Проверить, есть ли компилятор: в этом окне набери  where g++   или   where cl
echo  3. Собирать вообще не обязательно: готовый exe уже лежит в bin\LogicSandbox.exe
echo.

:end
pause
exit /b 0
