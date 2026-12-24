import itertools
exec(open('/tmp/games/n/psim.py').read().split("print('all found")[0].replace("print(","(lambda *a:None)("))
R=[l.split() for l in open('/tmp/games/g/mf2/wv6.txt') if l[0].isdigit()]
def run(skip=(),sk=()):
    rel=0x9AE7D49F; cnt=0; tp=0x3e044; j=0
    for n,f,e in L:
        for x in f:
            j+=1
            if n in skip or (j-1) in sk: continue
            s=1
            if x[0]!='#':
                cnt-=1
                if cnt<0:
                    if tp<=e: s=2; tp+=5
                    cnt=tp&7
            rel=(rel-s)&M; rel=((rel>>3)|(rel<<29))&M
    return rel
print(hex(run()),'want 0xfffdfa93')
N=[x[0] for x in L]
for k in range(1,8):
    for c in itertools.combinations(N,k):
        if run(skip=c)==0xff7ea508: print('not loaded:',c)
