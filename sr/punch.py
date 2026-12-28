# punch.py IMG... : give the free clusters of FAT16/FAT32 partitions in a raw image back to the host (hole punching)
import sys,struct,os,ctypes
libc=ctypes.CDLL(None,use_errno=True)
def hole(fd,o,n):
    r=libc.fallocate(fd,3,ctypes.c_long(o),ctypes.c_long(n))
    if r: raise OSError(ctypes.get_errno(),'fallocate')
def fat(f,base):
    f.seek(base); b=f.read(512)
    if b[510:512]!=b'\x55\xaa' or struct.unpack_from('<H',b,11)[0]!=512: return None
    spc,res,nf,root,ts16=struct.unpack_from('<BHBHH',b,13); fs16=struct.unpack_from('<H',b,22)[0]
    ts=ts16 or struct.unpack_from('<I',b,32)[0]; fs=fs16 or struct.unpack_from('<I',b,36)[0]
    if not spc or not nf or not fs: return None
    data=res+nf*fs+(root*32+511)//512; n=(ts-data)//spc
    if n<4085: return None
    f.seek(base+res*512); t=f.read(fs*512)
    a=struct.unpack_from('<%d%s'%(n+2,'H' if n<65525 else 'I'),t); 
    free=0; i=2
    while i<n+2:
        if a[i]&0xfffffff==0:
            j=i
            while j<n+2 and a[j]&0xfffffff==0: j+=1
            hole(f.fileno(),base+(data+(i-2)*spc)*512,(j-i)*spc*512); free+=j-i; i=j
        else: i+=1
    return free*spc*512
def parts(f):
    f.seek(0); m=f.read(512); out=[]
    if m[510:512]!=b'\x55\xaa': return out
    for k in range(4):
        ty,lba=m[446+16*k+4],struct.unpack_from('<I',m,446+16*k+8)[0]
        if ty in(5,15):
            e=lba
            while 1:
                f.seek(e*512); x=f.read(512)
                if x[510:512]!=b'\x55\xaa': break
                if x[450]: out.append((x[450],e+struct.unpack_from('<I',x,454)[0]))
                if x[466] not in(5,15): break
                e=lba+struct.unpack_from('<I',x,470)[0]
        elif ty: out.append((ty,lba))
    return out
for p in sys.argv[1:]:
    b0=os.stat(p).st_blocks*512
    with open(p,'r+b') as f:
        r=[(hex(t),l,fat(f,l*512) if t in(4,6,11,12,14) else None) for t,l in parts(f)]
        if not r: r=[('sf',0,fat(f,0))]
    print(p,b0>>20,'->',os.stat(p).st_blocks*512>>20,'MB',r)
