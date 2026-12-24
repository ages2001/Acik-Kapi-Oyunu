# every import of every DLL here against the exports of the DLL beside it
import subprocess,os,re,sys
os.chdir(sys.argv[1]); ex={}
def dump(f): return subprocess.run(['i686-w64-mingw32-objdump','-p',f],capture_output=True,text=True,errors='replace').stdout
fs=[f for f in os.listdir('.') if f.lower().endswith(('.dll','.exe'))]; d={f:dump(f) for f in fs}
low={f.lower():f for f in fs}
for f in fs:
    t=d[f]; i=t.find('[Ordinal/Name Pointer]'); ex[f]=set(re.findall(r'\[\s*\d+\](?: \+base\[\s*\d+\]\s+[0-9a-f]+)? (\S+)',t[i:])) if i>=0 else set()
for f in fs:
    cur=None
    for l in d[f].splitlines():
        m=re.search(r'DLL Name: (\S+)',l)
        if m: cur=low.get(m.group(1).lower()); continue
        if 'Export' in l and 'Table' in l: cur=None
        m=re.match(r'\s+[0-9a-f]+\s+(?:<none>|\d+|[0-9a-f]+)\s+(?:[0-9a-f]+\s+)?(\S+)$',l)
        if cur and m and m.group(1) not in ex[cur] and not re.fullmatch('[0-9a-f]+',m.group(1)): print(f,'needs',m.group(1),'of',cur)
print(len(fs),'files; exports of libstdc++:',len(ex.get('libstdc++-6.dll',())))
