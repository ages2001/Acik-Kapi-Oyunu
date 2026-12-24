# names.py : addresses of ef.out -> function names (msenv.pdb / csproj.pdb)
import re,subprocess,bisect,sys
T={}
def load(dll,pdb,base):
    o=subprocess.run(['python3','/home/claude/sr/sym.py',dll,pdb,'M','-f','.'],capture_output=True,text=True).stdout
    L=[]
    for l in o.splitlines():
        m=re.match(r'\s*(?:M\+)?(?:0x)?([0-9a-fA-F]+)\s+(\S.*)',l)
        if m: L.append((int(m.group(1),16),m.group(2)))
    L.sort(); return base,L
if __name__=='__main__': print(load(*sys.argv[1:3],0)[1][:5])
