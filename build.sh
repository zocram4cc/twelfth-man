#!/bin/sh
# Build xinput1_3.dll; copy it and 4cc.ini next to PES2017.exe to install.
cd "$(dirname "$0")" || exit 1
exec i686-w64-mingw32-g++ -std=c++17 -O2 -fno-exceptions -Wall -mstackrealign -shared -static -s \
    -o xinput1_3.dll twelfth_man.cpp xinput1_3.def -Wl,--enable-stdcall-fixup
