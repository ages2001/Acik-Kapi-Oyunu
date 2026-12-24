# gdb script: which REXSHIM exports the program calls (NAMES="A B ..."), and from where, for N hits
import gdb, struct, os, re, collections, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; REPO=os.environ['REPO']; gdb.execute("target remote %s/gdb.sock" % VM,to_string=True); inf=gdb.selected_inferior()
u=lambda a: struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
B=int(os.environ.get('BASE','3c000000'),16)
d=open(REPO+'/bin/x86/REXSHIM.dll','rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]; ib=struct.unpack_from('<I',d,pe+52)[0]
S={}
for l in open(REPO+'/build/obj/REXSHIM.map',errors='replace'):
    m=re.match(r'^([0-9a-f]{8})[*+ ]*\s+_rex_(\w+)@(\d+)',l)
    if m: S[m.group(2)]=(int(m.group(1),16)-ib+B,int(m.group(3))//4)
A={}
for n in os.environ['NAMES'].split():
    if n in S: gdb.Breakpoint('*0x%x'%S[n][0],type=gdb.BP_HARDWARE_BREAKPOINT if os.environ.get('HW') else gdb.BP_BREAKPOINT); A[S[n][0]]=n
    else: print('no',n)
C=collections.Counter(); F=collections.Counter(); t0=time.time(); N=int(os.environ.get('N','200')); k=0
while k<N and time.time()-t0<float(os.environ.get('SECS','90')):
    gdb.execute("continue",to_string=True); k+=1
    e=int(gdb.parse_and_eval('$eip'))&0xffffffff; sp=int(gdb.parse_and_eval('$esp'))&0xffffffff
    n=A.get(e,hex(e)); C[n]+=1; ra=u(sp); a=[u(sp+4+4*i) for i in range(min(S.get(n,(0,4))[1],13))]
    if F[(n,ra)]<int(os.environ.get('SHOW','2')): print('CALL',n,'from %08x'%ra,' '.join('%x'%x for x in a)); gdb.flush()
    F[(n,ra)]+=1
print('hits',k,'in %.0f s'%(time.time()-t0))
for n,v in C.most_common(): print('N',v,n)
for (n,r),v in F.most_common(20): print('F',v,n,'%08x'%r)
gdb.execute("delete"); gdb.execute("detach")
