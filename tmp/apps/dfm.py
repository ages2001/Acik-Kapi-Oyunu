# dfm.py PICKLE FORM : Delphi / C++Builder form resource as text
import pickle,struct,sys
b=pickle.load(open(sys.argv[1],'rb'))[sys.argv[2]]; o=4
def s1():
    global o
    n=b[o]; r=b[o+1:o+1+n]; o+=1+n; return r.decode('latin1')
def val():
    global o
    t=b[o]; o+=1
    if t==0: return None
    if t==1:
        r=[]
        while b[o]!=0: r.append(val())
        o+=1; return r
    if t==2: o+=1; return struct.unpack('b',b[o-1:o])[0]
    if t==3: o+=2; return struct.unpack('<h',b[o-2:o])[0]
    if t==4: o+=4; return struct.unpack('<i',b[o-4:o])[0]
    if t==5: o+=10; return 'ext'
    if t in(6,7): return ("'" if t==6 else '')+s1()+("'" if t==6 else '')
    if t==8: return False
    if t==9: return True
    if t==10: n=struct.unpack('<I',b[o:o+4])[0]; o+=4+n; return '{bin %d}'%n
    if t==11:
        r=[]
        while 1:
            x=s1()
            if not x: return set(r)
            r.append(x)
    if t==12: n=struct.unpack('<I',b[o:o+4])[0]; o+=4+n; return "'"+b[o-n:o].decode('latin1')+"'"
    if t==13: return 'nil'
    if t==14:
        r=[]
        while b[o]!=0:
            if b[o] in (2,3,4): val()
            assert b[o]==1; o+=1; it=[]
            while b[o]!=0: it.append((s1(),val()))
            o+=1; r.append(it)
        o+=1; return r
    if t==15: o+=4; return struct.unpack('<f',b[o-4:o])[0]
    if t in(16,17,19): o+=8; return 'q'
    if t==18: n=struct.unpack('<I',b[o:o+4])[0]; o+=4+2*n; return "'"+b[o-2*n:o].decode('utf-16le')+"'"
    if t==20: n=struct.unpack('<I',b[o:o+4])[0]; o+=4+n; return "'"+b[o-n:o].decode('utf8')+"'"
    raise Exception('type %d at %d'%(t,o))
def obj(ind):
    global o
    if b[o]&0xf0==0xf0:
        f=b[o]&15; o+=1
        if f&2: val()
    c=s1(); n=s1(); print('  '*ind+n+': '+c)
    while b[o]!=0: k=s1(); print('  '*ind+'  .'+k+' = '+str(val())[:110])
    o+=1
    while b[o]!=0: obj(ind+1)
    o+=1
obj(0)
