# calls.gdb.py - who calls ADDR (first instruction): N hits, return addresses of D frames of raw stack.  VM, ADDR, N, OUT
import gdb, os, struct, json, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote %s/gdb.sock" % os.environ['VM']); inf=gdb.selected_inferior()
b=gdb.Breakpoint('*0x%x'%int(os.environ['ADDR'],16), gdb.BP_HARDWARE_BREAKPOINT, internal=True); H=[]; t0=time.time()
for i in range(int(os.environ.get('N','200'))):
    gdb.execute("continue", to_string=True); esp=int(gdb.parse_and_eval('$esp'))&0xffffffff
    try: s=struct.unpack('<48I', bytes(inf.read_memory(esp,192)))
    except Exception: s=()
    H.append(s)
print('%d hits in %.1f s'%(len(H),time.time()-t0)); json.dump(H,open(os.environ.get('OUT','/tmp/apps/calls.json'),'w')); b.delete(); gdb.execute("detach")
