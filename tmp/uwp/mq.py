#!/usr/bin/env python3
# query the WinRT table: mq.py c CLASS | i IFACE
import struct,sys
d=open('/home/claude/wt/uwp/src/winrt/wrtmeta.bin','rb').read()
h=[struct.unpack_from('<II',d,4+8*i) for i in range(8)]
nm=lambda o:d[h[6][1]+o:d.index(b'\0',h[6][1]+o)].decode()
I=[struct.unpack_from('<16sIIHBBHH',d,h[0][1]+32*i) for i in range(h[0][0])]
T=[struct.unpack_from('<IHH',d,h[3][1]+8*i) for i in range(h[3][0])]
C=[struct.unpack_from('<IHHHHII',d,h[4][1]+20*i) for i in range(h[4][0])]
def an(a):
    c=chr(a[0])
    if c in'oe': return tn(struct.unpack_from('<H',a,1)[0])
    if c=='v': return tn(struct.unpack_from('<H',a,2)[0])
    return ['?','UInt8','Int16','UInt16','Int32','UInt32','Int64','UInt64','Single','Double','Char16','Boolean','String','','','','Guid'][a[1]]
def iname(i):
    x=I[i]
    if x[4]!=3: return nm(x[1])
    o=h[5][1]+4*x[7]; return nm(I[x[6]][1]).split('`')[0].split('.')[-1]+'<'+','.join(an(d[o+4*k:o+4*k+4]) for k in range(x[5]))+'>'
def tn(t):
    n,k,i=T[t]
    return nm(n) if n else iname(i) if i<len(I) else '(open)'
def sig(o):
    p=h[2][1]+o; r=[]
    while d[p]:
        c=d[p]; p+=1; out='*' if c&0x80 else ''; c=chr(c&0x7f); ar=''
        if c in 'aAr': ar=c+'[]'; c=chr(d[p]); p+=1
        if c in 'oe': r.append(ar+tn(struct.unpack_from('<H',d,p)[0])+out); p+=2
        elif c=='v': r.append(ar+tn(struct.unpack_from('<H',d,p+1)[0])+'/%d'%d[p]+out); p+=3
        else: r.append(ar+{'b':'u8','h':'u16','i':'int','l':'i64','f':'float','d':'double','s':'HSTRING','g':'GUID','T':'T','U':'U'}[c]+out)
    return ', '.join(r)
def show(i):
    x=I[i]; df=I[x[6]] if x[4]==3 else x
    print('  ',iname(i)); 
    for k in range(df[3]):
        a,b=struct.unpack_from('<II',d,h[1][1]+8*(df[2]+k)); print('      %d %s(%s)'%(k+6,nm(a),sig(b)))
if __name__=='__main__':
    short='-s' in sys.argv; av=[a for a in sys.argv[1:] if a!='-s']
    for q in av[1:]:
        if av[0]=='c':
            for c in C:
                if nm(c[0])==q or nm(c[0]).endswith('.'+q):
                    print('CLASS',nm(c[0]),'base',nm(C[c[1]][0]) if c[1]!=0xffff else '-','flags',c[2])
                    for k in range(c[3]):
                        i,f=struct.unpack_from('<HH',d,h[5][1]+c[5]+4*k)
                        if short: print('   ',iname(i))
                        else: show(i)
                    for k in range(c[4]):
                        i,f=struct.unpack_from('<HH',d,h[5][1]+c[6]+4*k); print('  factory',{1:'ctor',2:'static',4:'compose'}[f]); show(i)
        else:
            for i in range(len(I)):
                if I[i][4]!=3 and (nm(I[i][1])==q or nm(I[i][1]).endswith('.'+q)): show(i)
