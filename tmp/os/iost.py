import subprocess,re,time,sys
def g():
    t=subprocess.run(['python3','/tmp/os/hmp.py','info blockstats'],capture_output=True,text=True).stdout.split('\n')[0]
    return {k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',t)}
a=g(); t0=time.time(); time.sleep(float(sys.argv[1]) if len(sys.argv)>1 else 10); b=g(); dt=time.time()-t0
r=b['rd_operations']-a['rd_operations']; w=b['wr_operations']-a['wr_operations']
print('%.1f s: %d reads (%.1f/s, %.0f KB/s, %.2f ms each), %d writes (%.1f/s, %.0f KB/s, %.2f ms each)'%(dt,r,r/dt,(b['rd_bytes']-a['rd_bytes'])/1024/dt,(b['rd_total_time_ns']-a['rd_total_time_ns'])/1e6/max(r,1),w,w/dt,(b['wr_bytes']-a['wr_bytes'])/1024/dt,(b['wr_total_time_ns']-a['wr_total_time_ns'])/1e6/max(w,1)))
