#!/bin/bash
# disf.sh DLL PDB START STOP : disassembly with symbol names (RVA, hex)
D=$1; P=$2; python3 - "$D" "$3" "$4" > /tmp/disf.$$ <<'PY'
import sys, pefile, subprocess, re
d, a, b = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 16)
p = pefile.PE(d, fast_load=True); ib = p.OPTIONAL_HEADER.ImageBase; sz = p.OPTIONAL_HEADER.SizeOfImage
o = subprocess.run(['objdump', '-d', '-M', 'intel', '--start-address=0x%x' % (ib + a), '--stop-address=0x%x' % (ib + b), d], capture_output=True, text=True).stdout
for l in o.splitlines()[7:]:
    f = l.split('\t')
    if len(f) < 3: continue
    t = f[0].strip().rstrip(':'); s = f[2]
    s = re.sub(r'\b0x([0-9a-f]{5,8})\b', lambda m: 'MOD+%x' % (int(m[1], 16) - ib) if ib <= int(m[1], 16) < ib + sz else m[0], s)
    print('%6x: %s' % (int(t, 16) - ib, s))
PY
python3 /home/claude/sr/sym.py $D $P MOD < /tmp/disf.$$; rm -f /tmp/disf.$$
