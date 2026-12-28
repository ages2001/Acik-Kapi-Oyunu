"""stubs35.py DIR : functions the DLLs of a system export without code (only a return value / an error), with what REXSHIM has for them"""
import sys,os,pefile,re
from capstone import *
md=Cs(CS_ARCH_X86,CS_MODE_32); D=sys.argv[1]; R='/home/claude/RetroExtender/'
have={}
for l in open(R+'src/shim/exports.txt'):
    l=l.split('#')[0].split()
    if len(l)>=2: have[l[0]]=l[1]
fix=open(R+'src/common/rexfix.h').read(); host=open(R+'src/common/rexhost.h').read() if os.path.exists(R+'src/common/rexhost.h') else ''
for dll in ('gdi32','user32','kernel32','advapi32','shell32','comdlg32','ole32','ntdll','comctl32','winmm','version','rpcrt4','oleaut32','setupapi','winspool.drv','wsock32','netapi32','imm32','psapi','lz32','mpr'):
    f=[x for x in os.listdir(D) if x.lower() in (dll,dll+'.dll')]
    if not f: continue
    p=pefile.PE(D+'/'+f[0],fast_load=True); p.parse_data_directories([0]); b=p.OPTIONAL_HEADER.ImageBase
    if not hasattr(p,'DIRECTORY_ENTRY_EXPORT'): continue
    out=[]
    for s in p.DIRECTORY_ENTRY_EXPORT.symbols:
        if not s.name or s.forwarder: continue
        a=s.address; L=[]
        for k in range(2):
            L=[]
            for i in md.disasm(p.get_data(a,64),b+a):
                L.append((i.mnemonic,i.op_str))
                if i.mnemonic in('ret','jmp') or len(L)>9: break
            if len(L)==1 and L[0][0]=='jmp' and L[0][1].startswith('0x'): a=int(L[0][1],16)-b; continue
            break
        if not L or L[-1][0]!='ret': continue
        t=' '.join(m+' '+o for m,o in L)
        body=[(m,o) for m,o in L[:-1] if not(m=='push' and o=='ebp') and not(m=='mov' and o=='ebp, esp') and not(m=='pop' and o=='ebp') and m not in('nop',)]
        sle=[o for m,o in body if m=='push' and o in('0x78','0x32','0x57')]
        simple=len(body)<=1 and all(m in('xor','mov','sub') and o.startswith('eax') and '[' not in o for m,o in body)
        err=len(body)<=4 and sle and any(m=='call' for m,o in body)
        if simple or err:
            n=s.name.decode(); v=have.get(n); m=re.search(r'\{ "%s", ([^}]*) \}'%re.escape(n),fix)
            out.append((n,'err' if err else (body[0][1] if body else 'ret'),v,m.group(1) if m else ('host' if '"%s"'%n in host else '')))
    print('==',dll,len(out))
    for n,k,v,m in out: print('  %-34s %-12s %-40s %s'%(n,k,v or '-',m))
