# orig + new -> msi.patch -> MSI.DLL
python3 - <<'P'
import subprocess,os
p='/home/claude/wt/games/src/wine/msi.patch'; s=open(p).read(); h=s[:s.index("--- a/")]
os.chdir('/tmp/games/wmsi'); out=h
for f in sorted(os.listdir('new')):
    if os.path.isfile('new/'+f) and not f.endswith(('.orig','.rej')):
        out+=subprocess.run(['diff','-u','--label','a/'+f,'--label','b/'+f,'orig/'+f,'new/'+f],capture_output=True,text=True,errors='surrogateescape').stdout
open(p,'w',errors='surrogateescape').write(out)
P
cd /home/claude/wt/games; REX_WINE_SRC=/tmp/games/ws OUT=/tmp/games/wo nice bash tools/mkwine.sh msi 2>&1 | grep -v "sql.y\|_errno\|\^~" ; cp /tmp/games/wo/msi.dll runtime/rosrt/msi.dll
