# nsishdr.py FILE OUT : the decompressed header (strings, entries) of an NSIS installer (LZMA solid / non-solid, zlib, bzip2 not)
import sys, struct, lzma
f=open(sys.argv[1],'rb').read(); i=f.find(b'\xef\xbe\xad\xdeNullsoftInst'); 
print('firstheader at', hex(i-4)); fl,_,=struct.unpack('<II',f[i-4:i+4]); lh,la=struct.unpack('<II',f[i+16:i+24]); print('flags',hex(fl),'header',lh,'all',la)
d=f[i+24:i+24+la]
print(d[:16].hex())
def un(b,limit=None):
    p=b[0]; lc=p%9; p//=9; lp=p%5; pb=p//5; ds=struct.unpack('<I',b[1:5])[0]
    z=lzma.LZMADecompressor(lzma.FORMAT_RAW,filters=[{'id':lzma.FILTER_LZMA1,'dict_size':ds,'lc':lc,'lp':lp,'pb':pb}])
    return z.decompress(b[5:],max_length=limit or -1)
out=None
for start in (0,1,4,5):
    try:
        o=un(d[start:],lh+8)
        if len(o)>=lh: out=o; print('lzma at',start,len(o)); break
    except Exception as e: print(start,e)
if out is None: sys.exit('not decoded')
open(sys.argv[2],'wb').write(out)
