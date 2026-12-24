#!/bin/bash
# make.sh : 86Box 39586b1 for 32-bit Windows, with symbols (test build only), in /home/claude/86box
set -e; K=/tmp/games/n/86box32; W=/home/claude/86box; mkdir -p $W/pk/f $W/pk/root $W/pk/host $W/pk/deb; cd $W
[ -d 86box ] || { GIT_LFS_SKIP_SMUDGE=1 git clone -q --depth 1 https://github.com/86Box/86box 86box; }
cd 86box; git log -1 --format=%h; git apply $K/86box-39586b1-32bit.patch; cd ..
cp $K/{tc.cmake,pc.sh,i128.h,ti.c,get.py} pk/; chmod +x pk/pc.sh; cd pk
while read p; do case $p in old.zst|oal.zst) continue;; esac; curl -sSf -o "f/$p" "https://repo.msys2.org/mingw/mingw32/$(python3 -c "import urllib.parse,sys;print(urllib.parse.quote(sys.argv[1]))" "$p")" || echo "gone: $p"; done < $K/msys2-packages.txt
for p in f/*.pkg.tar.*; do tar -xf "$p" -C root --wildcards 'mingw32/bin/*.dll' 'mingw32/include' 'mingw32/lib' 'mingw32/share/qt5/plugins' 'mingw32/share/qt5/mkspecs' 2>/dev/null || true; done
cd deb; apt-get download qtbase5-dev-tools qttools5-dev-tools qttools5-dev libvulkan-dev libqt5core5t64 libqt5xml5t64 libicu74 libdouble-conversion3 libmd4c0 libpcre2-16-0 > /dev/null 2>&1; for d in *.deb; do dpkg-deb -x $d ../host; done; cd ..
H=$W/pk/host; B=root/mingw32/bin; for t in moc rcc uic qmake qdbusxml2cpp qdbuscpp2xml; do printf '#!/bin/sh\nLD_LIBRARY_PATH=%s/usr/lib/x86_64-linux-gnu exec %s/usr/lib/qt5/bin/%s "$@"\n' $H $H $t > $B/$t.exe; chmod +x $B/$t.exe; done
echo '#include <windows.h>' > root/mingw32/include/Windows.h; cp -r host/usr/include/{vulkan,vk_video} root/mingw32/include/; cp /usr/i686-w64-mingw32/lib/libsetupapi.a root/mingw32/lib/libSetupAPI.a
i686-w64-mingw32-gcc-posix -O2 -msse2 -c ti.c -o ti.o; cd $W; cp $K/conf.sh .
bash conf.sh -DCMAKE_C_FLAGS_RELEASE="-O2 -g1 -DNDEBUG" -DCMAKE_CXX_FLAGS_RELEASE="-O2 -g1 -DNDEBUG" "-DCMAKE_EXE_LINKER_FLAGS=-L$W/pk/root/mingw32/lib $W/pk/ti.o -static-libstdc++ -static-libgcc" 2>&1 | tail -2
export LD_LIBRARY_PATH=$H/usr/lib/x86_64-linux-gnu; nice -n 12 ninja -C b32 -j1 -k 0 > b32.log 2>&1; tail -1 b32.log
