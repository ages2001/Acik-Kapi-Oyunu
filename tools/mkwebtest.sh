#!/usr/bin/env bash
# mkwebtest.sh CPPWINRT_INCLUDE [NAME] - src/test/webtest.cpp (svctest.cpp) -> build/obj/webtest.exe  (tools/mkuwpt.sh tells what CPPWINRT_INCLUDE is)
# by the Retro Driver Consortium (initial development: ages2001)
set -eu; N="${2:-webtest}"
HERE="$(cd "$(dirname "$0")/.." && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
G="$(ls -d /usr/lib/gcc/i686-w64-mingw32/*-posix | tail -1)/include/c++"
{ echo "LIBRARY REXSHIM.DLL"; echo EXPORTS; for f in WindowsCreateString@12 WindowsCreateStringReference@16 WindowsDuplicateString@8 WindowsDeleteString@4 WindowsGetStringRawBuffer@8 WindowsGetStringLen@4 WindowsPreallocateStringBuffer@12 WindowsPromoteStringBuffer@8 WindowsDeleteStringBuffer@4 WindowsConcatString@12; do echo "$f"; done; } > "$T/s.def"
i686-w64-mingw32-dlltool -k -d "$T/s.def" -l "$T/libs.a"
clang++ --target=i686-w64-mingw32 -O1 -std=c++20 -march=i686 -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -I"$1" -isystem "$G" -isystem "$G/i686-w64-mingw32" -isystem "$G/backward" -Wno-everything -c -o "$T/w.o" "$HERE/src/test/$N.cpp"
i686-w64-mingw32-g++ -static -s -o "$HERE/build/obj/$N.exe" "$T/w.o" "$T/libs.a" -lole32 -loleaut32 -lruntimeobject -luser32
