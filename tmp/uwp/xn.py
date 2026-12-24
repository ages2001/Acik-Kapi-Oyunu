import re
t=open('StableXbfIndexes.g.h').read()
def en(name):
    b=re.search(r'enum class '+name+r'[^{]*\{(.*?)\n    \}',t,re.S).group(1)
    return [(m[1],int(m[2])) for m in re.finditer(r'(\w+) = (\d+)',b)]
T=en('StableXbfTypeIndex'); P=en('StableXbfPropertyIndex')
print(len(T),len(P),T[-1],P[-1],P[:5])
x=open('xa/XbfFormat/XbfFrameworkTypes.cs',encoding='utf-8-sig').read()
def arr(n):
    b=re.search(n+r'\s*=\s*(?:new string\[\]\s*)?[\{\[](.*?)\n    [\}\]];',x,re.S).group(1)
    return re.findall(r'"([^"]*)"|(null)',b)
tn=[a or None for a,_ in arr('typeNames')]; pn=[a or None for a,_ in arr('propertyNames')]
print(len(tn),len(pn),tn[:4],pn[:6],tn[-1],pn[-1])
bad=0
for (n,i) in T:
    if 1<=i<=len(tn) and tn[i-1] and tn[i-1].split('.')[-1]!=n: bad+=1; print('T',i,n,tn[i-1]) if bad<25 else 0
print('type diff',bad); bad=0
for (n,i) in P:
    if 1<=i<=len(pn) and pn[i-1] and not n.endswith(pn[i-1].split('.')[-1]): bad+=1; print('P',i,n,pn[i-1]) if bad<25 else 0
print('prop diff',bad)
