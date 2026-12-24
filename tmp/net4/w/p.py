s=open('/tmp/net4/w/ef.py').read()
s=s.replace('for x in sites: gdb.execute("hbreak *0x%x"%(x),to_string=True)','''import re
num={}; cnt={}
for x in sites:
    m=re.search(r'reakpoint (\\d+)',gdb.execute("hbreak *0x%x"%(x),to_string=True)); num[x]=m.group(1)''')
s=s.replace("    k+=1; e=R('eip');","    k+=1; e=R('eip'); cnt[e]=cnt.get(e,0)+1\n    if cnt[e]==3 and e in num: gdb.execute('delete '+num[e])\n   ")
open('/tmp/net4/w/ef.py','w').write(s)
