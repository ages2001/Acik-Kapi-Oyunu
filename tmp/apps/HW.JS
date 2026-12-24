const {Worker}=require('worker_threads'); const p='C:/PROGRA~1/MICROS~4/RESOUR~1/APP/EXTENS~1/MS-VSC~1.JS-/SRC/HASH.JS'; const t0=Date.now();
const w=new Worker(p); w.on('error',e=>console.log('error',e)); w.on('exit',c=>console.log('exit',c,Date.now()-t0)); w.on('online',()=>console.log('online',Date.now()-t0)); let n=0;
w.on('message',m=>{console.log('message',JSON.stringify(m),Date.now()-t0); if(++n==3)setTimeout(()=>w.terminate(),500)});
w.postMessage({type:0,file:'C:/WORK/SUM.JS',mode:0,id:1}); w.postMessage({type:1,data:'hello',mode:0,id:2}); w.postMessage({type:2,file:'C:/WORK/SUM.JS',expected:'00',checkNode:true,id:3});
setTimeout(()=>{console.log('no answer?',n); process.exit(n==3?0:1)},60000).unref();
