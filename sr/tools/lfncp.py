#!/usr/bin/env python3
"""lfncp.py IMAGE[@@OFF] SRCDIR ::/DEST - copy a folder's files to a FAT image as NT 3.1 with REX would hold them: 8.3 names and _REXLFN.TXT"""
import os,sys,subprocess,re,tempfile
img,src,dst=sys.argv[1:4]
def sh(*a): return subprocess.run(a,capture_output=True,text=True)
def ok83(n):
    m=re.fullmatch(r"([^. ]{1,8})(?:\.([^. ]{1,3}))?",n); return bool(m) and not re.search(r'[+,;=\[\]]',n)
def go(s,d):
    sh('mmd','-i',img,d); lines=[]; used=set(); names=sorted(os.listdir(s))
    for n in names:
        if ok83(n): used.add(n.upper())
    for n in names:
        if ok83(n): short=n.upper(); 
        else:
            b,_,e=n.rpartition('.') if '.' in n else (n,'',''); b=re.sub(r'[+,;=\[\]]','_',re.sub(r'[ .]','',b)).upper()[:6]; e=e.upper()[:3]; k=1
            while True:
                t='~%d'%k; short=b[:8-len(t)]+t+('.'+e if e else '')
                if short not in used: break
                k+=1
            used.add(short)
        if short!=n: lines.append(short+'\t'+n)
        p=os.path.join(s,n)
        if os.path.isdir(p): go(p,d+'/'+short)
        else:
            r=sh('mcopy','-o','-i',img,p,d+'/'+short)
            if r.returncode: print('failed',p,r.stderr); sys.exit(1)
    if lines:
        with tempfile.NamedTemporaryFile('w',delete=False,newline='') as f: f.write(''.join(l+'\r\n' for l in lines))
        sh('mcopy','-o','-i',img,f.name,d+'/_REXLFN.TXT'); os.unlink(f.name)
go(src,dst)
