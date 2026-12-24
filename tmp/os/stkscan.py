import struct,sys,re
st=open('/tmp/os/stack.bin','rb').read(); base=0xf70000
w=struct.unpack('<%dI'%(len(st)//4),st)
# module ranges of the process (from DBGRUN's list, by preferred bases) 
M=[(0x400000,0xb77000,'NPP'),(0xb80000,0xb86000,'IMM32'),(0xb90000,0xdc0000,'REXSHIM'),(0xdc0000,0xddf000,'REXUNI'),(0xde0000,0xe24000,'REXCORE'),(0x7bdd0000,0x7beea000,'RXCOMCTL'),(0x7c0d0000,0x7c136000,'SHLWAPI'),(0x7c4e0000,0x7c53c000,'MSVCRT'),(0x7fe00000,0x7fecb000,'SHELL32'),(0xbff60000,0xbff6f000,'USER32'),(0xbff30000,0xbff55000,'GDI32'),(0xbff70000,0xbffd8000,'KERNEL32'),(0xbfef0000,0xbfef8000,'ADVAPI32')]
def mod(x):
    for a,b,n in M:
        if a<=x<b: return '%s+%x'%(n,x-a)
def show(a,n):
    i=(a-base)//4
    for k in range(i,i+n):
        m=mod(w[k])
        if m: print('%08x: %08x %s'%(base+4*k,w[k],m))
a=int(sys.argv[1],16); show(a,int(sys.argv[2]))
