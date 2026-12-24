import json,sys
d=open('/tmp/apps/cr/net.txt',encoding='utf-8',errors='replace').read()
try: j=json.loads(d)
except Exception: k=d.rfind('},\n'); j=json.loads(d[:k+1]+']}')
C=j['constants']; ET={v:k for k,v in C['logEventTypes'].items()}; ST={v:k for k,v in C['logSourceType'].items()}; NE={v:k for k,v in C['netError'].items()}
ev=j['events']; t0=int(ev[0]['time']); print(len(ev),'events over %.0f s'%((int(ev[-1]['time'])-t0)/1000)); w=sys.argv[1]; ids=set()
for r in range(3):
    for e in ev:
        s=json.dumps(e.get('params',{}))
        if (r==0 and w in s) or e['source']['id'] in ids:
            ids.add(e['source']['id'])
            sd=e.get('params',{}).get('source_dependency')
            if r and sd: ids.add(sd['id'])
n=0
for e in ev:
    if e['source']['id'] in ids and n<int(sys.argv[2]):
        q={k:(NE.get(v,v) if k=='net_error' else v) for k,v in e.get('params',{}).items() if k in('net_error','url','source_dependency','address','address_list','group_id','timeout','host','proxy_chain','os_error','error')}
        print('%7.1f'%((int(e['time'])-t0)/1000),e['source']['id'],ST[e['source']['type']][:20],ET[e['type']],{0:'',1:'BEGIN',2:'END'}[e['phase']],str(q)[:120]); n+=1
