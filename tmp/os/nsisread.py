# list entries of an NSIS 3 (Unicode) header: python3 nsisread.py hdr.bin [from] [to] | grep ...
import sys,struct
h=open(sys.argv[1],'rb').read()
flags,=struct.unpack_from('<I',h,0)
blk=[struct.unpack_from('<II',h,4+8*i) for i in range(8)]   # pages,sections,entries,strings,langtables,ctlcolors,bgfont,data
print('flags %x'%flags,blk,file=sys.stderr)
eo,en=blk[2]; so,_=blk[3]; lo,ln=blk[4]
def s(i):
    if i<0: return '$(LSTR_%d)'%(-i-1)
    p=so+2*i; o=''
    while p+1<len(h):
        c,=struct.unpack_from('<H',h,p); p+=2
        if c==0: break
        if c in(1,2,3,4):
            n,=struct.unpack_from('<H',h,p); p+=2
            v=(n&0x7f)|((n>>8)&0x7f)<<7
            o+={4:'${sh%x}'%n,3:'$%d'%v,2:'$(sh%x)'%n,1:'$(L%d)'%v}[c]
        else: o+=chr(c)
    return o
if __name__=='__main__':
    a=int(sys.argv[2]) if len(sys.argv)>2 else 0; b=int(sys.argv[3]) if len(sys.argv)>3 else en
    for k in range(a,min(b,en)):
        e=struct.unpack_from('<7i',h,eo+28*k)
        print(k,e[0],e[1:],end='')
        t=[s(x) for x in e[1:] if 0<x<(len(h)-so)//2 and x>20]
        print('  |',' | '.join(t)[:260])
