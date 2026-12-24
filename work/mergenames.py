# one-off: add Windows XP's NTOSKRNL/HAL export names to rexk_names.txt
import pefile, re, sys
def ex(p):
    pe=pefile.PE(p); r={}
    for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
        if not e.name: continue
        sec=pe.get_section_by_rva(e.address)
        r[e.name.decode()]=('F' if sec and sec.Characteristics&0x20000000 else 'D', e.address, pe)
    return r
X='/tmp/xpx/raw/WINDOWS/system32/'
xk=ex(X+'ntoskrnl.exe'); xh=ex(X+'hal.dll'); nd=ex(X+'ntdll.dll')
o31=set(ex('/tmp/s31/NTOSKRNL.EXE'))|set(ex('/tmp/s31/HAL.DLL'))
path='/home/claude/RetroExtender/src/kernel/rexk_names.txt'
lines=open(path).read().splitlines()
head=[l for l in lines if l.startswith('#') or not l.strip()]
cur={}
for l in lines:
    if l[:1] in 'FDIJZ': p=l.split(); cur[p[1]]=p[0]+((' '+p[2]) if len(p)>2 else '')
def svcargs(n):
    for cand in (n, 'Nt'+n[2:] if n.startswith('Zw') else n, 'Zw'+n[2:] if n.startswith('Nt') else n):
        if cand in nd:
            k,a,pe=nd[cand]; b=pe.get_data(a,24)
            if b[0]!=0xB8: return None
            i=b.find(b'\xc2')
            j=b.find(b'\xc3')
            if i>0 and (j<0 or i<j): return b[i+1]|(b[i+2]<<8)
            if j>0: return 0
    return None
added=0
for n,(k,a,pe) in list(xk.items())+list(xh.items()):
    if n in cur: continue
    kind=k
    if n not in o31 and re.match(r'^(Zw|Nt)[A-Z]',n) and k=='F':
        s=svcargs(n)
        if s is not None: kind='Z %d'%s
    cur[n]=kind; added+=1
# Zw/Nt already listed as F but missing in 3.1 -> Z
for n in list(cur):
    if cur[n]=='F' and n not in o31 and re.match(r'^(Zw|Nt)[A-Z]',n):
        s=svcargs(n)
        if s is not None: cur[n]='Z %d'%s
out=[]
for l in head:
    out.append(l)
    if l.startswith('# D name'):
        out.append('# J name : data REXK keeps itself (KeTickCount, MmSystemRangeStart, NtBuildNumber...)')
        out.append('# Z name n : a system service the kernel does not export: REXK calls it by the')
        out.append('#            number in the system\'s NTDLL.DLL (n: bytes of arguments)')
body=[('%s %s'%(cur[n].split()[0],n))+((' '+cur[n].split()[1]) if len(cur[n].split())>1 else '') for n in sorted(cur, key=lambda s:(s.lower(),s))]
out=[l for l in out if l.strip()!='']
txt='\n'.join(out).replace('# The functions and data of the NTOSKRNL.EXE and HAL.DLL of Windows NT 3.1\n# and 3.51, and the newer ones REXK implements.','# The functions and data of the NTOSKRNL.EXE and HAL.DLL of Windows NT 3.1,\n# 3.51 and XP, and the newer ones REXK implements.')
open(path,'w',newline='\r\n').write(txt+'\n\n'+'\n'.join(body)+'\n')
print('added',added,'total',len(body),'Z',sum(1 for n in cur if cur[n].startswith('Z')))
