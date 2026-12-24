# gdb script: N random samples of the user-mode call chain (a sample every WAIT seconds of free running)
import gdb, struct, os, re, time, collections
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
REPO=os.environ['REPO']; VM=os.environ['VM']; N=int(os.environ.get('N','30')); D=int(os.environ.get('DEPTH','14')); C=collections.Counter(); L=collections.Counter(); ker=0; oth=0
os.environ['SYMS']=''
code=open('/tmp/apps/sympart.py').read()
got=0; tries=0
while got<N and tries<N*8:
    tries+=1
    gdb.execute("target remote %s/gdb.sock" % VM,to_string=True); inf=gdb.selected_inferior()
    if tries==1: exec(code)
    e=reg('eip')
    if e>=0x80000000: ker+=1
    else:
        M=mods()
        if any(n.upper()==os.environ.get('MOD','WINAMP.EXE') for b,s,n in M):
            got+=1
            w=lambda a: next(('%s+%x'%(n.split('.')[0],a-b) for b,s,n in M if b<=a<b+s),None)
            sp=reg('esp'); blk=rd(sp,1500*4); r=[]
            for i in range(0,len(blk)-3,4):
                v=struct.unpack_from('<I',blk,i)[0]; x=w(v)
                if not x: continue
                p=rd(v-7,7)
                if len(p)==7 and (p[2]==0xe8 or (p[5]==0xff and p[6]&0x38==0x10) or (p[4]==0xff and p[5]&0x38==0x10) or (p[1]==0xff and p[2]&0x38==0x10)): r.append(x)
                if len(r)>=D: break
            L[w(e) or hex(e)]+=1; C[' < '.join(r)]+=1
        else: oth+=1
    gdb.execute("detach",to_string=True); time.sleep(float(os.environ.get('WAIT','0.15')))
print('samples',got,'kernel',ker,'other',oth)
for k,v in L.most_common(12): print('AT',v,k)
for k,v in C.most_common(int(os.environ.get('TOP','14'))): print('CH',v,k)
