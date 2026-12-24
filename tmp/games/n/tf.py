import sys,struct,io,contextlib
src=open('/tmp/games/n/frzc.py').read().split("live = set()")[0]; sys.argv=['frzc.py',sys.argv[1],'x']+sys.argv[2:]
with contextlib.redirect_stdout(io.StringIO()): exec(src)
pa=int(sys.argv[3],16)   # physical address of eip in the trap frame
w=[int(x) for x in m[pa//4-26:pa//4+6]]
names=['dbgebp','dbgeip','dbgarg','dbgptr','tcs','tesp','dr0','dr1','dr2','dr3','dr6','dr7','gs','es','ds','edx','ecx','eax','prev','exc','fs','edi','esi','ebx','ebp','err','eip','cs','efl','esp','ss']
print(' '.join('%s=%08x'%(n,v) for n,v in zip(names,w)))
for a in sys.argv[4:]:
    a=int(a,16); b=mem(a,64); print('%08x:'%a, ' '.join('%08x'%x for x in struct.unpack('<16I',b)) if b else 'not there')
