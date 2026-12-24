H=/home/claude/86box/pk
export LD_LIBRARY_PATH=$H/host/usr/lib/x86_64-linux-gnu PKG_CONFIG=$H/pc.sh
cmake -G Ninja -S /home/claude/86box/86box -B /home/claude/86box/b32 -DCMAKE_TOOLCHAIN_FILE=$H/tc.cmake -DCMAKE_BUILD_TYPE=Release \
 -DPKG_CONFIG_EXECUTABLE=$H/pc.sh -DQT=ON -DUSE_QT6=OFF -DDYNAREC=OFF -DDISCORD=OFF -DVNC=OFF -DFLUIDSYNTH=OFF -DRTMIDI=OFF -DSOUNDCANVAS=OFF -DMUNT=OFF -DLIBRASHADER=OFF -DSTATIC_BUILD=OFF -DDISASM=ON -DRDV2X_FOUNDATION=OFF -DRDV2X_REGISTER_RESEARCH_CARDS=OFF \
 -DQt5LinguistTools_DIR=$H/host/usr/lib/x86_64-linux-gnu/cmake/Qt5LinguistTools \
 -DQt5_DIR=$H/root/mingw32/lib/cmake/Qt5 "$@"
