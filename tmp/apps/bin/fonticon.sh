#!/bin/bash
source /home/claude/out/office/env.sh; $V q key esc >/dev/null; sleep 2
E=$(python3 - <<'P'
m={}
for l in open('/home/claude/wt/apps/build/obj/REXSHIM.map',encoding='latin1'):
    w=l.split()
    if len(w)==2 and w[1].startswith('_rex_'): m[w[1][5:].split('@')[0]]=w[0].rstrip('*+')
print(''.join(',0x'+m[n] for n in 'GetObjectW GetObjectA DeleteObject GetDIBits SetDIBits CreateDIBSection GetBitmapBits FrameRect'.split() if n in m))
P
); NARG=4 EXTRA="$E" /tmp/apps/bin/oglc.sh POWERPNT 1a10000 /tmp/apps/of2.txt 440 199 45 '^GdipCreateLineBrushFromRectWithAngle|^GdipCreateHBITMAPFromBitmap'
