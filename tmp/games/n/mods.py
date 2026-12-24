# mods.py : the loader's list of whatever program is on the processor: base, flags, count, name
import sys, re, os, struct, time
sys.argv=[sys.argv[0],'0','0']
exec(open('/tmp/games/n/livestk.py').read().split("teb = int")[0])
t0=time.time()
while time.time()-t0<40:
    cmd('stop'); t=H('info registers')
    if int(re.search(r'CPL=(\d)',t).group(1))==3: break
    cmd('cont'); time.sleep(0.05)
fs=int(re.search(r'FS =[0-9a-f]+ ([0-9a-f]+)',t).group(1),16)
a=rd(fs+0x30,4); print("teb %x"%fs, ["%x"%x for x in a]); peb=a[0]; b=rd(peb,8); print(["%x"%x for x in b]); ldr=b[3]; c=rd(ldr,8); print(["%x"%x for x in c]); h=ldr+0xc; e=c[3]; n=0
while e!=h and n<60:
    v=rd(e,15); print('%08x flags %08x count %x entry %x %s'%(v[6],v[13],v[14]&0xffff,v[7],wstr(v[12],v[11]&0xffff))); e=v[0]; n+=1
cmd('cont')
