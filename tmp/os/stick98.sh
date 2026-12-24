export EXTRA='-device piix3-usb-uhci,id=uh -drive if=none,id=u,file=/home/claude/vm/os98/stick.img,format=raw,cache=unsafe -device usb-storage,id=st,bus=uh.0,drive=u,removable=on,serial=REX00000001'
