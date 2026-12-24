#!/usr/bin/env python3
# xbfd.py FILE(.xbf or .pri) [-o DIR]: compiled pages as text
import sys,struct,re,os
U=struct.unpack_from
N=open('/home/claude/wt/uwp/src/winrt/xbfnames.bin','rb').read(); assert N[:4]==b'XBFN'; nt,np=U('<II',N,4)
cs=lambda o:N[o:N.index(b'\0',o)].decode()
TY=[cs(U('<I',N,12+4*i)[0]) for i in range(nt)]; PR=[(cs(U('<I',N,12+4*nt+8*i)[0]),TY[U('<I',N,16+4*nt+8*i)[0]]) for i in range(np)]
class Bad(Exception): pass
class X:
    def __init__(s,b):
        s.b=b; at=20+48+64; n=U('<I',b,at)[0]; at+=4; s.str=[]
        for i in range(n): k=U('<I',b,at)[0]; s.str.append(b[at+4:at+4+2*k].decode('utf-16le')); at+=4+2*k+2
        def tab(at,z): n=U('<I',b,at)[0]; return [U('<%dI'%(z//4),b,at+4+z*i) for i in range(n)],at+4+z*n
        s.asm,at=tab(at,8); s.ns,at=tab(at,8); s.ty,at=tab(at,12); s.pr,at=tab(at,12); s.xns,at=tab(at,4); s.sec,at=tab(at,8); s.base=at
    def t(s,i):
        if i&0x8000: return short(TY[i&0x7fff]) if (i&0x7fff)<nt else '?%x'%i
        
        if i>=len(s.ty): return '?type%x'%i
        a=s.ty[i]; return (s.str[s.ns[a[1]][1]]+'.' if not a[0]&2 and a[1]<len(s.ns) else '')+s.str[a[2]]
    def p(s,i,own=0):
        if i&0x8000:
            if (i&0x7fff)>=np: return '?prop%d'%(i&0x7fff)
            n,o=PR[i&0x7fff]; return short(o)+'.'+n
        if i>=len(s.pr): return '?pr%x'%i
        a=s.pr[i]; return s.t(a[1]&0x7fff if not a[1]&0x8000 else a[1])+'.'+s.str[a[2]]
def short(t): return t.replace('Windows.UI.Xaml.Controls.','').replace('Windows.UI.Xaml.','')
class C:
    def __init__(s,x,sec,at=0): s.x=x; s.p=x.base+x.sec[sec][0]+at; s.e=x.base+x.sec[sec][1]; s.o=s.p-at; s.b=x.b
    def r1(s):
        if s.p>=s.e: raise Bad('end')
        s.p+=1; return s.b[s.p-1]
    def r2(s): v=U('<H',s.b,s.p)[0]; s.p+=2; return v
    def r4(s): v=U('<I',s.b,s.p)[0]; s.p+=4; return v
    def rf(s): v=U('<f',s.b,s.p)[0]; s.p+=4; return v
    def r7(s):
        v=k=0
        while 1:
            b=s.r1(); v|=(b&127)<<k; k+=7
            if not b&128: return v
    def rs(s): n=s.r4(); v=s.b[s.p:s.p+2*n].decode('utf-16le'); s.p+=2*n; return v
    def st(s): return s.x.str[s.r2()]
    def con(s):
        k=s.r1()
        if k in(1,2): return str(k==2)
        if k==3: return '%g'%s.rf()
        if k==4: return '%di'%struct.unpack('<i',struct.pack('<I',s.r4()))[0]
        if k==5: return repr(s.st())
        if k==6: return 'thick(%g,%g,%g,%g)'%tuple(s.rf() for _ in range(4))
        if k==7: a=s.r4(); return 'grid(%s,%g)'%(['auto','px','*'][a] if a<3 else a,s.rf())
        if k==8: return '#%08X'%s.r4()
        if k==9: return repr(s.rs())
        if k==10: return 'null'
        if k==11: t=s.r2(); return 'enum(%s,%d)'%(s.x.t(t),s.r4())
        raise Bad('constant %d'%k)
out=[]
def w(d,*a): out.append('  '*d+' '.join(str(v) for v in a))
def absent(c,d):
    for _ in range(c.r7()):
        at=c.r7(); l=[]
        for _ in range(c.r7()): l.append('%s(%s)'%(c.x.t(c.r2()),c.st()))
        w(d,'IF at',at,l)
def style(c,d,sec,ext):
    for i in range(c.r7()):
        k=c.r7(); k=k&0x50 if k&0x40 else k&0x3f
        if k in(0x40,0x50):
            if not ext:
                c.r2()
                if k==0x40: c.r2()
            at=c.r7(); w(d,'Setter whole at',at); run(c.x,sec,at,d+1,1); continue
        name=c.x.p(c.r2()) if k&0x10 else c.st()+' of '+c.x.t(c.r2())
        if k&0x20: w(d,'Setter',name,'=',c.con())
        elif k&4: w(d,'Setter',name,'=',repr(c.st()))
        else: at=c.r7(); w(d,'Setter',name,'%x at'%k,at); run(c.x,sec,at,d+1,1 if k&8 else 2)
def dic(c,d,sec,ver):
    for _ in range(c.r7()): k=c.st(); at=c.r7(); w(d,'KEY',repr(k)); run(c.x,sec,at,d+1,1)
    m=[c.st() for _ in range(c.r7())]; w(d,'also keys',m) if m else 0
    for _ in range(c.r7()): k=c.st(); at=c.r7(); w(d,'STYLE FOR',k); run(c.x,sec,at,d+1,1)
    if ver==3:
        for q in range(2):
            for _ in range(c.r7()):
                k=c.st()
                for _ in range(c.r7()): at=c.r7(); w(d,('KEY* ','STYLE FOR* ')[q]+k,at); run(c.x,sec,at,d+1,1)
        absent(c,d)
    else:
        if ver==1: c.r7()
        m=[c.st() for _ in range(c.r7())]
def states(c,d,sec,ver):
    l=[c.r7() for _ in range(c.r7())]; w(d,'state -> group',l)
    for i in range(c.r7()):
        n=c.st(); a=c.r7(); b=c.r7(); pt=[c.r7() for _ in range(c.r7())]; st=[[c.r7() for _ in range(c.r7())] for _ in range(c.r7())]; tr=[c.r7() for _ in range(c.r7())]; ss=[c.r7() for _ in range(c.r7())]; z=c.r7()
        w(d,'STATE',repr(n),'group',a,'f',b,'props',pt,'trig?',st,tr,ss,z)
    for i in range(c.r7()): w(d,'GROUP',repr(c.st()),c.r7(),c.r7())
    for i in range(c.r7()): a=c.st(); b=c.st(); w(d,'TRANSITION',a,'->',b,c.r7())
    w(d,'x',c.r7()); w(d,'y',[(c.r7(),c.r7(),c.r7()) for _ in range(c.r7())]); w(d,'z',[c.r7() for _ in range(c.r7())]); w(d,'q',c.r7()); w(d,'names',[c.st() for _ in range(c.r7())])
def rtd(c,d):
    sec=c.r7(); n=c.r7(); m=c.r7(); a=[c.st() for _ in range(n)]; b=[c.st() for _ in range(m)]; t=c.r7(); w(d,'DATA kind',t,'part',sec,'static',a,'theme',b)
    if t in(2,8,11): style(c,d+1,sec,t==11); (absent(c,d) if t==11 else 0)
    elif t==7: dic(c,d+1,sec,0)
    elif t==371: dic(c,d+1,sec,1)
    elif t==10: dic(c,d+1,sec,3)
    elif t in(1,3,4,5,420):
        states(c,d+1,sec,t); w(d+1,'--- its part',sec)
        run(c.x,sec,0,d+2,0)
    elif t in(6,9,745,746):
        w(d+1,'deferred',c.st())
        if t not in(745,746): w(d+1,[(c.x.p(c.r2()),c.con()) for _ in range(c.r7())])
        if t==9: c.r7()
        run(c.x,sec,0,d+2,0)
    else: raise Bad('data %d'%t)
def run(x,sec,at,d,how):
    c=C(x,sec,at); d0=d; lv=0
    while c.p<c.e:
        was=c.p-c.o; k=c.r1()
        if k==1: w(d,'{'); d+=1; lv+=1
        elif k==2: d-=1; lv-=1; w(d,'}')
        elif k in(3,18):
            a=c.r2(); w(d,'namespace',a,c.rs())
            if k==18: d+=1; lv+=1
        elif k==4: w(d,'value',c.con())
        elif k in(7,32): w(d,('set' if k==7 else 'setmarkup'),x.p(c.r2()),'= last')
        elif k==8: w(d,'add')
        elif k==9: w(d,'add with its type as key')
        elif k==10: w(d,'add with key',c.con())
        elif k==11: w(d,'x:Class',c.rs())
        elif k==12: w(d,'connect',c.con())
        elif k==13: w(d,'x:Name',c.con())
        elif k==14: w(d,'x:Uid',c.con())
        elif k==15: rtd(c,d)
        elif k==17:
            p=x.p(c.r2()); s2=c.r7(); a=c.r7(); b=c.r7(); l=[c.st() for _ in range(a+b)]; w(d,'TEMPLATE for',p,'part',s2,l); run(x,s2,0,d+1,0)
        elif k==19: w(d,'into',x.p(c.r2()),'{'); d+=1; lv+=1
        elif k==20: w(d,'new',x.t(c.r2()),'{'); d+=1; lv+=1
        elif k in(21,22): w(d,'new',x.t(c.r2()),'from',c.con(),'{' ); d+=1; lv+=1
        elif k==23: w(d-1,'  is a',x.t(c.r2()))
        elif k in(24,25): w(d,'is',x.t(c.r2()),'from',c.con())
        elif k in(26,27): w(d,'set',x.p(c.r2()),'=',c.con())
        elif k==28: a=x.p(c.r2()); w(d,'set',a,'= property',x.p(c.r2()))
        elif k==29: a=x.p(c.r2()); w(d,'set',a,'= type',x.t(c.r2()))
        elif k in(30,36): a=x.p(c.r2()); w(d,'set',a,'= {%s %s}'%('Static' if k==30 else 'Theme',c.con()))
        elif k==31: a=x.p(c.r2()); w(d,'set',a,'= {TemplateBinding',x.p(c.r2())+'}')
        elif k in(33,40): d-=1; lv-=1; w(d,'} give' if k==33 else '} give markup')
        elif k in(34,35): w(d,'{%s %s}'%('Static' if k==34 else 'Theme',c.con())); 
        elif k==38: w(d,'if',x.t(c.r2()),x.str[c.r2()])
        elif k==39: w(d,'endif')
        else: raise Bad('step %d at %x'%(k,was))
        if how==2 or (how==1 and lv==0 and k in(2,33,40,34,35)): return
b=open(sys.argv[1],'rb').read(); od=sys.argv[3] if len(sys.argv)>3 else None
for m in re.finditer(b'XBF\0',b):
    q=b[m.start():]
    if U('<I',q,12)[0]!=2: continue
    out=[]; 
    try: x=X(q); run(x,0,0,0,0)
    except Exception as e: out.append('!!! %s %s'%(type(e).__name__,e))
    c=[l for l in out if 'x:Class' in l]; n=c[0].split()[-1] if c else 'part%x'%m.start(); n+='_%x'%m.start()
    print(n,len(out),'lines',x.b[12:20].hex(),out[-1] if '!!!' in out[-1] else '')
    if od: os.makedirs(od,exist_ok=True); open(od+'/'+n+'.txt','w').write('\n'.join(out))
