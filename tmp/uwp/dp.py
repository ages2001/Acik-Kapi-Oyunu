# dp.py NAME [OWNERPART]: what is set for a property the program registers (last 8 of each)
import sys,re
L=[l.split(b']',1)[-1][8:].decode('latin-1').rstrip() for l in open('/tmp/uwp/wpfx/drive_c/T/TR.TXT','rb').read().split(b'\n') if b'T|' not in l[:80]]
for i,l in enumerate(L):
    m=re.search(r'Register(Attached)?\("%s".*DependencyProperty\((\w+)\)'%sys.argv[1],l)
    if m and '= 0' in l:
        p=m.group(2); u=[(k,x) for k,x in enumerate(L) if 'SetValue' in x and p in x and '...' in x]; g=[(k,x) for k,x in enumerate(L) if 'GetValue' in x and p in x and '= 0' in x]
        print(i,p,'set',len(u),'get',len(g)); [print('  ',k,x[:140]) for k,x in u[-4:]+g[-3:]]
