#!/usr/bin/env python3
"""mkzones.py ZONEINFO windowsZones.xml > src/winrt/wrtzones.h : the time zones by their IANA names
by the Retro Driver Consortium (initial development: ages2001)

ZONEINFO: the folder zoneinfo of the Python package tzdata (IANA's data, public domain); only the rule that is valid from now on is taken,
the last line of each file.  windowsZones.xml: Unicode CLDR (Unicode License v3): what Windows calls the zone, and its first name by country."""
import os,re,sys,xml.etree.ElementTree as ET
R=sys.argv[1]; Z={}
for d,_,fs in os.walk(R):
    for f in fs:
        p=os.path.join(d,f); b=open(p,'rb').read()
        if b[:4]==b'TZif': Z[os.path.relpath(p,R).replace(os.sep,'/')]=b.rstrip(b'\n').rsplit(b'\n',1)[-1].decode('ascii')
def off(s,i):
    m=re.compile(r'([+-]?)(\d+)(?::(\d+))?(?::(\d+))?').match(s,i); v=int(m[2])*60+int(m[3] or 0); return (-v if m[1]=='-' else v),m.end()
def name(s,i):
    if s[i]=='<': j=s.index('>',i); return s[i+1:j],j+1
    m=re.compile('[A-Za-z]+').match(s,i); return m[0],m.end()
def rule(s):
    m=re.fullmatch(r'M(\d+)\.(\d)\.(\d)(?:/(-?\d+)(?::(\d+))?)?',s); assert m,s
    t=120 if m[4] is None else int(m[4])*60+(int(m[5] or 0)*(-1 if m[4][0]=='-' else 1)); return int(m[1]),int(m[3]),int(m[2]),t          # month, weekday, week, minutes
def tz(s):
    a,i=name(s,0); std,i=off(s,i)
    if i==len(s): return std,0,(0,0,0,0),(0,0,0,0),a,''
    b,i=name(s,i); dst=std-60
    if s[i]!=',': dst,i=off(s,i)
    r=s[i+1:].split(','); return std,dst-std,rule(r[0]),rule(r[1]),a,b
rules=[]; 
def ri(s):
    t=tz(s)
    if t not in rules: rules.append(t)
    return rules.index(t)
W={}; first={}; wn=[]
for m in ET.parse(sys.argv[2]).getroot().iter('mapZone'):
    w=m.get('other'); wn.append(w) if w not in wn else None
    for t in m.get('type').split():
        W.setdefault(t,wn.index(w))
        first.setdefault((w,m.get('territory')),t)
alias={'Asia/Kolkata':'Asia/Calcutta','Asia/Kathmandu':'Asia/Katmandu','Asia/Yangon':'Asia/Rangoon','Asia/Ho_Chi_Minh':'Asia/Saigon','Europe/Kyiv':'Europe/Kiev','America/Nuuk':'America/Godthab','Atlantic/Faroe':'Atlantic/Faeroe','Pacific/Chuuk':'Pacific/Truk','Pacific/Pohnpei':'Pacific/Ponape','Pacific/Kanton':'Pacific/Enderbury','Africa/Asmara':'Africa/Asmera','America/Argentina/Buenos_Aires':'America/Buenos_Aires','America/Indiana/Indianapolis':'America/Indianapolis'}
print("""/* wrtzones.h - time zones by their IANA names; written by tools/mkzones.py, do not edit
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The rules: IANA's time zone data (public domain), as they are from now on.
 * What Windows calls a zone: Unicode CLDR, windowsZones.xml, (C) Unicode, Inc., Unicode License v3.
 *
 * ZR: minutes west of Greenwich, minutes more west in summer, when summer time begins and ends (month, weekday, week, minutes of that
 * day by the clock before), the short names.  ZW: Windows' names, and the first zone of each in the world.  ZN: name, its rule, its Windows name (255: none). */""")
print('static const struct { short std, dst; BYTE m1, w1, k1, m2, w2, k2; short t1, t2; const char *a, *b; } ZR[] = {')
names=sorted(Z,key=lambda s:s.encode()); rows=[]
for n in names:
    a=alias.get(n,n); w=W.get(n,W.get(a,255)); rows.append((n,ri(Z[n]),w))
for s,d,x,y,a,b in rules: print('    { %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, "%s", "%s" },'%(s,d,x[0],x[1],x[2],y[0],y[1],y[2],x[3],y[3],a,b))
print('};\nstatic const struct { const char *w, *n; } ZW[] = {')
for w in wn: print('    { "%s", "%s" },'%(w,first[(w,'001')]))
print('};\nstatic const struct { const char *n; BYTE r, w; } ZN[] = {')
l='   '
for n,r,w in rows:
    q=' { "%s", %d, %d },'%(n,r,w)
    if len(l)+len(q)>158: print(l); l='   '
    l+=q
print(l+'\n};')
