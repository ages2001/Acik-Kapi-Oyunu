#!/bin/bash
# wc31.sh FILE.C [OUT.EXE] : console test program for NT 3.1 (Open Watcom, subsystem 3.10)
export WATCOM=/opt/watcom PATH=/opt/watcom/binl64:$PATH INCLUDE=/opt/watcom/h:/opt/watcom/h/nt
o=${2:-$(basename "${1%.*}").EXE}; wcl386 -q -bt=nt -l=nt -fe="$o" "$1" advapi32.lib user32.lib gdi32.lib 2>&1 | grep -v "^$" | head -20
python3 -I - "$o" <<'PY'
import sys,struct
f=open(sys.argv[1],'r+b'); d=f.read(); pe=struct.unpack_from('<I',d,0x3c)[0]
f.seek(pe+24+48); f.write(struct.pack('<HH',3,10)); f.close()
PY
