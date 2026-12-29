#!/bin/sh
# Кросс-сборка exe под Windows. Нужен zig (https://ziglang.org) либо MinGW-w64 gcc:
#   ZIG="zig" ./build.sh          -> zig c++ -target x86_64-windows-gnu
#   CXX="x86_64-w64-mingw32-g++" ./build.sh
set -e
SRC="src/core.cpp src/sim.cpp src/json.cpp src/project.cpp src/app.cpp src/appdraw.cpp src/win32_main.cpp"
LIBS="-lgdiplus -lgdi32 -luser32 -lcomdlg32"
mkdir -p bin
if [ -n "$CXX" ]; then
    $CXX -std=c++17 -O2 -mwindows -static -o bin/LogicSandbox.exe $SRC $LIBS
else
    ZIG=${ZIG:-zig}
    $ZIG c++ -target x86_64-windows-gnu -O2 -std=c++17 -Wall -Wextra \
        -o bin/LogicSandbox.exe $SRC $LIBS -static -s -Wl,--subsystem,windows
fi
echo "готово: bin/LogicSandbox.exe"
