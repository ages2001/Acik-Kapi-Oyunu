# decode an NSIS 3 Unicode header: print strings and entries (for reading only)
import sys,struct,lzma
d=open(sys.argv[1],'rb').read()
i=d.find(b'\xef\xbe\xad\xdeNullsoftInst')
flags,=struct.unpack_from('<I',d,i-4); hl,al=struct.unpack_from('<II',d,i+16)
print('firsthdr at %x flags %x header %d archive %d'%(i-4,flags,hl,al),file=sys.stderr)
b=d[i+24:i+24+al]
props=b[:5]
# lzma raw: 5 byte props then stream
def dec(b):
    pb=b[0]; lc=pb%9; r=pb//9; lp=r%5; pbb=r//5; ds,=struct.unpack_from('<I',b,1)
    dcm=lzma.LZMADecompressor(format=lzma.FORMAT_RAW,filters=[{'id':lzma.FILTER_LZMA1,'dict_size':ds,'lc':lc,'lp':lp,'pb':pbb}])
    return dcm.decompress(b[5:],max_length=hl+4)
o=dec(b)
n,=struct.unpack_from('<I',o,0); h=o[4:4+hl]
open(sys.argv[2],'wb').write(h); print(n,len(h))
