import sys,struct
for f in sys.argv[1:]:
    d=open(f,'rb').read(); n=struct.unpack_from('<I',d,28)[0]; print('==',f,len(d),d[:4])
    for i in range(n):
        o=struct.unpack_from('<I',d,32+4*i)[0]; t=d[o:o+4]; s=struct.unpack_from('<I',d,o+4)[0]; print(t,s)
        if t==b'Aon9':
            w=struct.unpack_from('<%dI'%(s//4),d,o+8); print(' '.join('%08x'%x for x in w[:40]))
        if t in(b'ISGN',b'OSGN'): print(d[o+8:o+8+s].hex())
