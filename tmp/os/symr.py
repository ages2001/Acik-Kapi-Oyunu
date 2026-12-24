import re,sys
t=open('/home/claude/wt/os/build/obj/REXSHIM.map',encoding='latin-1').read()
s=sorted(set((int(a,16),n) for a,n in re.findall(r'\b([0-9a-f]{8})[+*s ]*\s+(\S+)',t)))
for a in sys.argv[1:]:
    v=int(a,16)+0x3c000000; c=[x for x in s if x[0]<=v]; print(a,c[-1][1], hex(v-c[-1][0]))
