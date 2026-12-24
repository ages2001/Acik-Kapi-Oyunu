import sys
exec(open('/tmp/net4/samp.py').read().split("cnt=collections.Counter()")[0])
import pefile,bisect
def syms(f,b=None):
    p=pefile.PE(f,fast_load=True); p.parse_data_directories(directories=[0]); B=b or p.OPTIONAL_HEADER.ImageBase
    s=sorted((B+e.address,e.name.decode()) for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name); return [x[0] for x in s],[x[1] for x in s],B,B+p.OPTIONAL_HEADER.SizeOfImage
M=[syms('/tmp/net4/ntdll31.dll'),syms('/tmp/net4/k31.dll')]
mp=[]
import re as R
for fn_,b in (('/home/claude/RetroExtender/build/obj/REXSHIM.map',0),('/home/claude/RetroExtender/build/obj/REXCORE.map',0)):
    a=[]
    for l in open(fn_,errors='replace'):
        m=R.match(r'([0-9a-f]{8})[*+ ]\s+(\S+)',l)
        if m and int(m[1],16)>0x3c000000: a.append((int(m[1],16),m[2]))
    a.sort(); mp.append(([x[0] for x in a],[x[1] for x in a],a[0][0]-0x1000,a[-1][0]+0x1000))
def name(a):
    for K,V,lo,hi in M+mp:
        if lo<=a<hi: i=bisect.bisect(K,a)-1; return V[i]+'+%x'%(a-K[i]) if i>=0 else hex(a)
    if 0x3b600000<=a<0x3bf00000: return 'clr+%x'%(a-0x3b600000)
    if 0x5a000000<=a<0x5a300000: return 'jit'
c=collections.Counter(); d=collections.Counter()
for i in range(N):
    r=h('info registers'); e=int(re.search(r'EIP=([0-9a-f]+)',r)[1],16); esp=int(re.search(r'ESP=([0-9a-f]+)',r)[1],16)
    if 0x771ac000<=e<0x771ad000:
        st=h('x /200wx 0x%x'%esp); w=[int(x,16) for x in re.findall(r'0x([0-9a-f]{8})',st)]
        t=[name(e).split('+')[0]]; last=None
        for x in w:
            n=name(x)
            if n and not n.startswith('Rtl') and n.split('+')[0]!=last: t.append(n); last=n.split('+')[0]
        c[t[0]]+=1; d[' < '.join(t[:7])]+=1
    time.sleep(0.01)
print(c.most_common(20)); 
for k,v in d.most_common(45): print(v,k[:260])
