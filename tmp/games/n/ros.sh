# ros.sh FILE... : runtime files (runtime/rosrt, their ROSRT names from mkpkg) with a new ROSRT.INI into the running games VM
source /tmp/games/n/g.sh; T=$(mktemp -d /tmp/games/n/rosXXXX)
python3 - "$T" "$@" <<'P'
import sys,re,shutil
s=open('/home/claude/wt/games/tools/mkpkg.py').read(); m=eval(re.search(r'ROSRT_83 = (\{.*?\})',s,re.S).group(1)); t=sys.argv[1]
for f in sys.argv[2:]: shutil.copy('/home/claude/wt/games/runtime/rosrt/'+f, t+'/'+m.get(f,f).upper())
P
python3 $REPO/tools/mkpkg.py --rosrt-ini $REPO/runtime/rosrt $T/ROSRT.INI; (printf '@echo off\r\n'; for f in $T/*.DLL; do printf 'del C:\\REXAPPS\\REX\\COM\\%s\r\n' $(basename $f); done; printf 'copy A:\\*.DLL C:\\REXAPPS\\REX\\ROSRT\r\ncopy A:\\ROSRT.INI C:\\REXAPPS\\REX\\ROSRT\r\nexit\r\n') > $T/R.BAT
$V fl $T/R.BAT $T/ROSRT.INI $T/*.DLL; $V run 'A:\R.BAT'; sleep 12
