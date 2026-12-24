import sys; sys.argv=[sys.argv[0]]+sys.argv[1:]
exec(open('/tmp/net4/samp.py').read().split("cnt=collections.Counter()")[0])
import pefile,bisect
p=pefile.PE('/tmp/net4/ntdll31.dll',fast_load=True); p.parse_data_directories(directories=[0]); B=p.OPTIONAL_HEADER.ImageBase
s_=sorted((B+e.address,e.name.decode()) for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name); K=[x[0] for x in s_]
c=collections.Counter(); d=collections.Counter()
for i in range(N):
    r=h('info registers'); e=int(re.search(r'EIP=([0-9a-f]+)',r)[1],16); esp=int(re.search(r'ESP=([0-9a-f]+)',r)[1],16)
    if 0x771a0000<=e<0x771d0000:
        n=s_[bisect.bisect(K,e)-1][1]; c[n]+=1
        st=h('x /12wx 0x%x'%esp); w=[int(x,16) for x in re.findall(r'0x([0-9a-f]{8})',st)]; d[(n,"%x"%(w[0] if w else 0))]+=1
    elif 0x3c098000<=e<0x3c09b000: d['%x'%e]+=1
    time.sleep(0.02)
print(c.most_common(20)); print(d.most_common(40))
