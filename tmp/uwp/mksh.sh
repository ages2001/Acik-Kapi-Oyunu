# compiles HLSL entries with MS compiler under wine: mksh.sh file.hlsl out.h entry:profile ...
set -e
export WD=:77; F=$1; O=$2; shift 2; T=$(mktemp -d /tmp/uwp/sh.XXXX); cp $F $T/x.hlsl; cd $T
echo "// $(basename $O) - made from $(basename $F) with Microsoft's D3DCompiler_47" > $O
for e in "$@"; do n=${e%%:*}; p=${e#*:}; /tmp/uwp/w.sh /tmp/uwp/fx/hc.exe x.hlsl $n $p $n.cso | tr -d '\r' | grep -i "error" || true; python3 -I - $n.cso $n >> $O <<'P'
import sys
d=open(sys.argv[1],'rb').read(); print('static const unsigned char %s[%d] = {'%(sys.argv[2],len(d))); print('\n'.join('    '+' '.join('0x%02X,'%b for b in d[i:i+32]) for i in range(0,len(d),32))); print('};')
P
done; rm -rf $T
