const m=process.argv[2]; const {Worker,SHARE_ENV}=require('worker_threads'); const o={eval:true}; if(m=='1')o.env={A:'1'}; if(m=='2')o.env=SHARE_ENV;
if(m=='3'){for(const k of Object.keys(process.env))if(!/^(path|systemroot|temp|tmp)$/i.test(k))delete process.env[k]; console.log(Object.keys(process.env));}
if(m=='4'){const c={...process.env}; console.log(Object.keys(c).filter(k=>typeof c[k]!='string')); }
const w=new Worker('require("worker_threads").parentPort.postMessage("hi "+Object.keys(process.env).length)',o); w.on('message',x=>console.log(m,'got',x)); w.on('exit',c=>console.log('exit',c)); w.on('error',e=>console.log('err',e));
