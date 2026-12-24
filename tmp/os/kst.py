exec(open('/tmp/os/ustk.py').read().split("n=int(sys.argv[1])")[0])
import time
for t in range(4):
    cmd({"execute":"stop"})
    r=hmp('info registers'); g=lambda k:int(re.search(k+r'=([0-9a-f]+)',r).group(1),16)
    e,sp=g('EIP'),g('ESP'); print('eip %x esp %x cpl %s ss %s'%(e,sp,re.search(r'CPL=(\d)',r).group(1),re.search(r'SS =([0-9a-f]+)',r).group(1)))
    w=[]
    for b in range(0,4096,64*4):
        x=words(sp+b,64)
        if len(x)<64: break
        w+=x
    idx=[k for k,v in enumerate(w) if v&0xffff in (0x137,0x13f)]
    print(len(w),idx[:12],[ '%x'%w[k] for k in idx[:12]])
    for k in idx[:2]: print('   ',' '.join('%x'%v for v in w[max(0,k-4):k+6]))
    cmd({"execute":"cont"}); time.sleep(0.2)
