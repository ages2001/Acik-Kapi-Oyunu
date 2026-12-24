import subprocess,re,sys,struct,collections,time
V=['python3','/home/claude/out/os/osvm.py','q','hmp']
def h(c): return subprocess.run(V+[c],capture_output=True,text=True).stdout
def mod(v):
    for a,b,n in ((0x400000,0x6b0000,'CDI'),(0xbff20000,0xbff48000,'GDI32'),(0xbff48000,0xbff70000,'USER32'),(0xbff70000,0xc0000000,'KERNEL32')):
        if a<=v<b: return '%s+%x'%(n,v-a)
    return None
for k in range(int(sys.argv[1])):
    r=h('info registers'); m=re.search(r'ESP=([0-9a-f]+)[\s\S]*?EIP=([0-9a-f]+)',r); s=re.search(r'SS =([0-9a-f]+) ([0-9a-f]+)',r); c=re.search(r'CS =([0-9a-f]+) ([0-9a-f]+)',r)
    sp=int(m.group(1),16); base=int(s.group(2),16); lin=base+(sp&0xffff) if base else sp
    x=h('x /1400xw 0x%x'%lin); w=[int(q,16) for l in x.splitlines() if ':' in l for q in re.findall(r'0x([0-9a-f]{8})',l.split(':',1)[1])]
    print(c.group(1),m.group(2),hex(lin),[mod(v) or hex(v) for v in w if (0x401000<=v<0x4cd000) or 0xbff21000<=v<0xbffc0000 or 0x10000000<v<0x7fffffff and v&0xffff0000 in (0x10000000,)][:26])
    time.sleep(1)
