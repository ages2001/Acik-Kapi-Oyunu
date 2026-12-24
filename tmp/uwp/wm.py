import re,sys,bisect
S=[]
for l in open('/home/claude/wt/uwp/build/obj/REXWRT.map',errors='replace'):
    r=re.match(r'^\s*([0-9a-fA-F]{8})[*+s]*\s+(\S+)',l)
    if r and r.group(1).lower().startswith('3c8'): S.append((int(r.group(1),16),r.group(2)))
S.sort(); A=[a for a,_ in S]
for x in sys.argv[1:]:
    a=int(x,16); a=a if a>0x3c800000 else a+0x3c800000; i=bisect.bisect_right(A,a)-1; print(x,S[i][1],'+%x'%(a-S[i][0]),'next',S[i+1][1])
