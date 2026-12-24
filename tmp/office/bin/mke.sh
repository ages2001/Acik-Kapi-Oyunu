#!/bin/bash
# adds a second FAT16 partition (E:) to the office worker's data disk image
set -e
img=/home/claude/vm/office/d351.raw
pgrep -f "qemu-system.*file=/home/claude/vm/office/" && { echo running; exit 1; }
python3 -I - "$img" <<'P'
import sys, struct, os
f=open(sys.argv[1],'r+b'); f.seek(446+16)
start=4177920; size=260*255*63
def chs(l):
    c=l//(255*63); h=(l//63)%255; s=l%63+1
    if c>1023: c,h,s=1023,254,63
    return bytes([h, s | ((c>>2)&0xC0), c&0xFF])
f.write(b'\0'+chs(start)+b'\x06'+chs(start+size-1)+struct.pack('<II',start,size))
f.truncate((start+size)*512+8225280)
P
mformat -v OFFSRC -t 260 -h 255 -s 63 -c 64 -H 4177920 -i "$img@@$((4177920*512))" ::
mdir -i "$img@@$((4177920*512))" ::
