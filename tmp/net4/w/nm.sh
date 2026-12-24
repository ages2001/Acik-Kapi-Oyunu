# nm.sh FILE : addresses of csproj/msenv in ef.out -> names
python3 - "$1" <<'P' > /tmp/net4/w/nm1.txt
import re,sys
def f(m):
    x=int(m.group(0),16)
    if 0x43d10000<=x<0x43f10000: return 'CS+%x'%(x-0x43d10000)
    if 0x3b220000<=x<0x3bc00000: return 'EN+%x'%(x-0x3b220000)
    return m.group(0)
print(re.sub(r'\b[34][0-9a-f]{7}\b',f,open(sys.argv[1]).read()))
P
cd /tmp/net4/v2; python3 /home/claude/sr/sym.py csproj.dll csproj.pdb CS < /tmp/net4/w/nm1.txt | python3 /home/claude/sr/sym.py msenv.dll msenv.pdb EN | sed 's/@@[A-Z0-9_@]*//g'
