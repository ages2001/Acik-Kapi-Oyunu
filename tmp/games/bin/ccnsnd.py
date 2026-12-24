# unpack the sounds of a Multimedia Fusion program (zlib streams whose content is a name and an MP3/OGG/WAV/MOD): ccnsnd.py FILE OUTDIR [from to]
import zlib,sys,os,mmap,struct
f=open(sys.argv[1],'rb'); b=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ); N=len(b)
at=int(sys.argv[3]) if len(sys.argv)>3 else 0; end=int(sys.argv[4]) if len(sys.argv)>4 else N; n=0
while at<end:
    i=min([x for x in (b.find(b'\x78\xda',at),b.find(b'\x78\x9c',at),b.find(b'\x78\x01',at)) if x>=0] or [N])
    if i>=end: break
    d=zlib.decompressobj()
    try: h=d.decompress(b[i:i+65536],600)
    except zlib.error: at=i+1; continue
    k=[h.find(x) for x in (b'ID3',b'OggS',b'RIFF',b'Extended Module',b'IMPM',b'\xff\xfb',b'\xff\xfa')]
    ok=[x for x in k if 0<=x<400]
    if not ok or len(h)<300: at=i+1; continue
    d=zlib.decompressobj(); o=[]; p=i
    try:
        while not d.eof and p<N: o.append(d.decompress(b[p:p+(1<<20)])); p+=1<<20
    except zlib.error as e: print('bad at',i,e); at=i+1; continue
    o=b''.join(o); used=min(p,N)-i-len(d.unused_data)
    s=min(ok); name=o[:s].decode('utf-16-le','replace').strip('\0')
    head=struct.unpack('<8I',b[i-32:i]) if i>=32 else ()
    kind={0:'mp3',1:'ogg',2:'wav',3:'xm',4:'it',5:'mp3',6:'mp3'}[k.index(s)]
    print('%2d at %9d: %8d -> %8d bytes, %s, name %r, before %s'%(n,i,used,len(o),kind,name,' '.join('%x'%x for x in head)),flush=True)
    if kind!='wav' : open(os.path.join(sys.argv[2],'s%02d.%s'%(n,kind)),'wb').write(o[s:])
    n+=1; at=i+used
