"""rxc.py FILE.RXC [CALL...] : the draw calls of a recorded picture, or those named in detail"""
import struct,sys
b=open(sys.argv[1],'rb').read(); want=[int(x) for x in sys.argv[2:]]
def f(d): return struct.unpack('<f',struct.pack('<I',d))[0]
o=0; n=0; T=[]
while o+8<=len(b):
    tag,sz=struct.unpack_from('<II',b,o); q=o+8; o=q+sz
    if tag==0x31435852: print('picture %dx%d formats %d %d'%struct.unpack_from('<4I',b,q))
    elif tag==2: print('   clear',struct.unpack_from('<4iIIfI',b,q),'before call',n)
    elif tag==3: T.append(struct.unpack_from('<4I',b,q))
    elif tag==4:
        prim,count,isz,verts,idxn,first=struct.unpack_from('<6I',b,q); tex=struct.unpack_from('<8i',b,q+24); p=q+56
        rs=struct.unpack_from('<210I',b,p); p+=840; tss=[struct.unpack_from('<33I',b,p+132*i) for i in range(8)]; p+=8*132; smp=[struct.unpack_from('<14I',b,p+56*i) for i in range(8)]; p+=8*56
        xf=[struct.unpack_from('<16f',b,p+64*i) for i in range(14)]; p+=14*64; mat=struct.unpack_from('<17f',b,p); p+=68; vp=struct.unpack_from('<4I2f',b,p); p+=24; p+=16*104; nl,=struct.unpack_from('<i',b,p); lights=p-16*104; p+=4
        el=[struct.unpack_from('<HHBBBB',b,p+8*i) for i in range(24)]; p+=192; nel,=struct.unpack_from('<i',b,p); p+=4; st=struct.unpack_from('<16I',b,p)
        s='%3d kind %d x %5d verts %5d'%(n,prim,count,verts)
        for i in range(8):
            t=tss[i]
            if t[1]<=1: break
            s+=' | op %d(%x,%x) a %d(%x,%x) ci %x ttf %x tex %d %s addr %d%d filt %d%d%d'%(t[1],t[2],t[3],t[4],t[5],t[6],t[11],t[24],tex[i],T[tex[i]] if tex[i]>=0 else '',smp[i][1],smp[i][2],smp[i][5],smp[i][6],smp[i][7])
        s+=' | blend %d %d/%d at %d f%d r%d z %d/%d cull %d light %d nl %d fog %d spec %d nn %d'%(rs[27],rs[19],rs[20],rs[15],rs[25],rs[24],rs[7],rs[14],rs[22],rs[137],nl,rs[28],rs[29],rs[143])
        if not want or n in want: print(s)
        if n in want:
            print('    decl',el[:nel],'strides',[x for x in st if x],'vp',vp)
            for i,nm in ((0,'view'),(1,'proj'),(2,'tex0'),(3,'tex1'),(10,'world')): print('    %-5s'%nm,' '.join('%.3f'%v for v in xf[i]))
            print('    local viewer',rs[142],'ambient %x'%rs[139],'material',['%.2f'%v for v in mat],'tfactor %x'%rs[60],'colorvertex',rs[141],'sources',rs[145],rs[146],rs[147],rs[148])
            for i in range(nl): print('    light',struct.unpack_from('<I25f',b,lights+104*i))
            print('    vertex',struct.unpack_from('<%df'%(st[0]//4),b,q+sz-sz+0) if 0 else '')
        n+=1
print(n,'calls,',len(T),'textures')
