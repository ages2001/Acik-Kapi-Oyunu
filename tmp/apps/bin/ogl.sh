#!/bin/bash
# ogl.sh OUT SECS [regex] : trace OGL.DLL's flat functions (GDI+ of Office) in EXCEL while PgDn / PgUp is pressed: name(args) -> status
source /home/claude/out/office/env.sh; R=${3:-'^Gdip(Draw|Fill|GraphicsClear|Set.*(Clip|Transform)|Reset(Clip|World)|Create.*(HDC|FromHWND|Cached|HBITMAP|Scan0|Graphics)|GetImageGraphics|SaveGraphics|RestoreGraphics|BeginContainer|EndContainer|GetVisibleClip|Is.*(Visible|ClipEmpty)|GetClip|DeleteGraphics|Flush|GetDC|ReleaseDC|SetPage|CreateMetafile|EnumerateMetafile|RecordMetafile|PlayMetafile)'}
export OGB=${OGB:-2700000}
BP=$(python3 - "$R" <<'P'
import re,sys,os; B0=int(os.environ["OGB"],16)
print(','.join('0x%x'%(B0+int(l.split()[1],16)) for l in open('/tmp/apps/ogl.exp') if re.search(sys.argv[1],l.split()[0])))
P
); echo "$(echo $BP | tr ',' '\n' | wc -l) functions"
(MODE=api PN=EXCEL MAXN=${MAXN:-4000} NARG=6 BP="$BP" OUT=/tmp/apps/ogl.raw exec timeout $2 gdb -q -batch -x /home/claude/sr/ntg.py >/tmp/apps/gdb.log 2>&1) & echo $! > /tmp/apps/mygdb.pid
sleep 20; $V q key pgdn >/dev/null; sleep 20; $V q key pgup >/dev/null; wait; rm -f /tmp/apps/mygdb.pid
python3 - $1 <<'P'
import re,sys,os; B0=int(os.environ["OGB"],16)
m={B0+int(l.split()[1],16):l.split()[0] for l in open('/tmp/apps/ogl.exp')}
o=open(sys.argv[1],'w')
for l in open('/tmp/apps/ogl.raw'):
    o.write(re.sub(r'(?:0x|\b)(2[78][0-9a-f]{5})\b',lambda x:m.get(int(x.group(1),16),x.group(1)),l))
P
wc -l $1
