import re,collections,bisect
syms=[]
for l in open('build/obj/REXDX.map',encoding='latin1'):
    g=re.match(r'^([0-9a-f]{8})[+*]?\s+(\S.*)$',l.strip())
    if g: syms.append((int(g[1],16),g[2]))
syms.sort(); A=[a for a,_ in syms]; C=collections.Counter(); T=0
for l in open('/tmp/uwp/prof.txt'):
    a=int(l.split()[0],16); T+=1
    if 0x3c600000<=a<0x3c6ca000:
        i=bisect.bisect_right(A,a)-1; C[(syms[i][1],(a-A[i])>>6<<6)]+=1
D=collections.Counter()
for (k,o),v in C.items(): D[k]+=v
print(T,D.most_common(12)); 
for (k,o),v in C.most_common(14): print(v,k,hex(o))
