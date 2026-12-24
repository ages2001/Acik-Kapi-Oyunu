W=[l.split() for l in open('/tmp/games/g/mf2/wv6.txt') if l[0].isdigit()]
M=0xffffffff; rel=0x9AE7D49F; out=[]
for w in W:
    r=int(w[4],16); out.append((rel-r)&M); rel=((r>>3)|(r<<29))&M
print('count per import (Wine):',''.join(str(x) if x<10 else '?' for x in out)); print('last',hex(rel))
exec(open('/tmp/games/n/psim.py').read().split("print('all found")[0].replace("print(","(lambda *a:None)("))
print([ (n,len(f)) for n,f,e in L])
