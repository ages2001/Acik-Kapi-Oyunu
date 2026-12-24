import itertools
exec(open('/tmp/games/n/psim.py').read().split("print('all found")[0].replace("print(","(lambda *a:None)("))
base_rel=0x9AE7D49F
W=[l.split() for l in open('/tmp/games/g/mf2/wv6.txt') if l[0].isdigit()]
print(hex(run()), 'want 0xfffdfa93')
def runx(cfg):
    """cfg: per import 'n' normal, 'i' an address inside [stub, descriptor), '0' nothing (ends the DLL's list)"""
N=[x[0] for x in L]
for k in range(1,8):
    for c in itertools.combinations(N,k):
        if run(skip=c)==0xff7ea508: print('not loaded:',c)
# one or two imports whose address counts for 0 or 2
def run2(ch):
    rel=base_rel; cnt=0; tp=0x3e044; ebx=0x3e000; j=0
    for n,f,e in L:
        for x in f:
            cnt-=1; s=1
            if cnt<0:
                if tp<=e: s=2; tp+=5
                cnt=tp&7
            s=ch.get(j,s); rel=(rel-s)&M; rel=((rel>>3)|(rel<<29))&M; j+=1
    return rel
print(hex(run2({})))
T=79
for a in range(T):
    for s in (0,1,2):
        if run2({a:s})==0xff7ea508: print('import',a,'counts',s)
for a in range(T):
    for b_ in range(a+1,T):
        for s in (0,1,2):
            for t in (0,1,2):
                if run2({a:s,b_:t})==0xff7ea508: print('imports',a,b_,'count',s,t)
