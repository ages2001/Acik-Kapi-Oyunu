import pefile,sys
from unicorn import *; from unicorn.x86_const import *
ree=pefile.PE('/tmp/net4/v2/ree0.dll'); RB=0x79000000
def mapped(p,base):
    p.relocate_image(base) if base!=p.OPTIONAL_HEADER.ImageBase else None
    b=bytearray(p.get_memory_mapped_image()); n=(p.OPTIONAL_HEADER.SizeOfImage+0xfff)&~0xfff; b+=bytes(n-len(b)); return bytes(b[:n])
d=pefile.PE(sys.argv[1]); DB=d.OPTIONAL_HEADER.ImageBase
u=Uc(UC_ARCH_X86,UC_MODE_32)
m=mapped(ree,RB); u.mem_map(RB,len(m)); u.mem_write(RB,m)
m=mapped(d,DB); u.mem_map(DB,len(m)); u.mem_write(DB,m)
u.mem_map(0x100000,0x20000); u.mem_map(0x10000,0x1000)
O=0x118000
tr=[]
def code(uc,a,s,x): tr.append((a,uc.reg_read(UC_X86_REG_EAX),uc.reg_read(UC_X86_REG_ECX),uc.reg_read(UC_X86_REG_EDX)))
u.hook_add(UC_HOOK_CODE,code)
def call(f,ecx,*a):
    sp=0x117000
    for x in reversed(a): sp-=4; u.mem_write(sp,(x&0xffffffff).to_bytes(4,'little'))
    sp-=4; u.mem_write(sp,(0x10000).to_bytes(4,'little')); u.reg_write(UC_X86_REG_ESP,sp); u.reg_write(UC_X86_REG_ECX,ecx); tr.clear()
    u.emu_start(RB+f,0x10000,count=2000000); return u.reg_read(UC_X86_REG_EAX)
print('init',hex(call(0x209d,O,DB,0)))
for n,f in (('NTHeaders',0x28cb),('CorHeader',0x23f0),('Format',0xaa1e),('CORFormat',0x224b2)):
    r=call(f,O,0x117800); v=int.from_bytes(u.mem_read(0x117800,4),'little'); print(n,v)
    if v:
        fs=[(0x28cb,0x2c2a),(0x23f0,0x27ba)]
        lo=RB+f; hi=lo+0x600
        L=[t for t in tr if lo<=t[0]<hi]; print('  last:',[hex(t[0]-RB) for t in L[-30:]]); break
