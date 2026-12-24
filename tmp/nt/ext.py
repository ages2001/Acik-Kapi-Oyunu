"""ext.py PATTERN OUTDIR : copy the one image of a (split) zip from the uploads (read only) into OUTDIR"""
import sys, os, glob, io, zipfile, shutil
class Split(io.RawIOBase):
    def __init__(s,fs): s.f=[open(x,'rb') for x in fs]; s.n=[os.path.getsize(x) for x in fs]; s.t=sum(s.n); s.p=0
    def seekable(s): return True
    def readable(s): return True
    def tell(s): return s.p
    def seek(s,o,w=0): s.p=o if w==0 else s.p+o if w==1 else s.t+o; return s.p
    def readinto(s,b):
        o=s.p; i=0
        while i<len(s.n) and o>=s.n[i]: o-=s.n[i]; i+=1
        if i==len(s.n): return 0
        s.f[i].seek(o); d=s.f[i].read(min(len(b),s.n[i]-o)); b[:len(d)]=d; s.p+=len(d); return len(d)
fs=sorted(glob.glob('/mnt/user-data/uploads/'+sys.argv[1]), key=lambda n:n[-3:])
z=zipfile.ZipFile(io.BufferedReader(Split(fs),1<<20))
for i in z.infolist():
    if i.is_dir(): continue
    n=os.path.basename(i.filename.replace('\\','/'))
    o=os.path.join(sys.argv[2], n)
    if os.path.exists(o): print('there already', o); continue
    with z.open(i) as a, open(o,'xb') as b: shutil.copyfileobj(a,b,1<<20)
    print(o, i.file_size, os.path.getsize(o))
