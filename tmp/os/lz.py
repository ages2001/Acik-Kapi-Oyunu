import sys,zipfile
src=open('/tmp/chk_split.py').read().split("a=z(['GTA-SA")[0]; exec(src)
def L(names):
    try:
        a=z(names); t=0
        for i in a.infolist():
            t+=i.file_size
            if i.file_size>20e6: print('   ',i.filename,i.file_size)
        print(names[0],'total',t)
    except Exception as e: print(names[0],'ERR',e)
import glob,os
U='/mnt/user-data/uploads/'
def g(p): return sorted(os.path.basename(x) for x in glob.glob(U+p))
def ext(L_): return sorted(L_,key=lambda n:n[-3:])
for p in ('*win95RTM_AHCI*','win98FE*','win2000test.zip','xp32_test*','XP64test*','*NT40SP1NEW*','*NT351.zip','*3.50_VMDK*'):
    L(ext(g(p)))
