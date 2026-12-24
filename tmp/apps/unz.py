# unz.py ZIP DEST [PREFIX] : an archive into a new folder (no paths that leave it, no links), only entries below PREFIX
import zipfile,sys,os
z=zipfile.ZipFile(sys.argv[1]); d=os.path.abspath(sys.argv[2]); pre=sys.argv[3] if len(sys.argv)>3 else ''
os.makedirs(d,exist_ok=False); n=0; b=0
for i in z.infolist():
    if i.is_dir() or not i.filename.startswith(pre): continue
    q=os.path.abspath(os.path.join(d,i.filename[len(pre):].replace('\\','/').lstrip('/')))
    if not q.startswith(d+os.sep) or (i.external_attr>>16)&0o170000==0o120000: print('left out',i.filename); continue
    os.makedirs(os.path.dirname(q),exist_ok=True); open(q,'wb').write(z.read(i)); n+=1; b+=i.file_size
print(n,'files',b,'bytes')
