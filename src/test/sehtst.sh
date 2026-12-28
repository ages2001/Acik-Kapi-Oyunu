# builds SEHTST.EXE from sehtst.c: one object for each kind of frame, one for the handler
F="--target=i686-pc-windows-msvc -O1 -w -fms-extensions -fno-builtin -fms-compatibility-version=19"
cd $(dirname $0); clang $F -fstack-protector-all -S -emit-llvm sehtst.c -o s4.ll && sed -i 's/_except_handler3/_except_handler4/g; /^declare.*@_except_handler4/d' s4.ll && clang $F -c s4.ll -o s4.obj
clang $F -DOLD -c sehtst.c -o s3.obj; clang $F -DH3 -c sehtst.c -o h3.obj
for o in s3 s4 h3; do i686-w64-mingw32-objcopy -R .sxdata $o.obj; done
i686-w64-mingw32-gcc -nostdlib -mwindows -Wl,-e,_start -Wl,--no-insert-timestamp,--major-os-version=4,--major-subsystem-version=4,--minor-subsystem-version=0 -o SEHTST.EXE s4.obj s3.obj h3.obj -lkernel32 -luser32; rm -f s4.ll s3.obj s4.obj h3.obj; ls -l SEHTST.EXE
