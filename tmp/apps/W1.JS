const m=process.argv[2]; const {Worker}=require('worker_threads'); console.log(m,process.version);
if(m=='1'){const w=new Worker('require("worker_threads").parentPort.postMessage("hi")',{eval:true}); w.on('message',x=>console.log('got',x)); w.on('exit',c=>console.log('exit',c)); w.on('error',e=>console.log('err',e));}
if(m=='2'){require('fs').writeFileSync('C:/WORK/WK.JS','require("worker_threads").parentPort.postMessage("hi file")'); const w=new Worker('C:/WORK/WK.JS'); w.on('message',x=>console.log('got',x)); w.on('exit',c=>console.log('exit',c)); w.on('error',e=>console.log('err',e));}
if(m=='3'){const w=new Worker('C:/PROGRA~1/MICROS~4/RESOUR~1/APP/EXTENS~1/MS-VSC~1.JS-/SRC/HASH.JS'); w.on('exit',c=>console.log('exit',c)); w.on('error',e=>console.log('err',e)); setTimeout(()=>w.terminate(),3000);}
if(m=='4'){const w=new Worker('C:/WORK/WK.JS'); w.postMessage({a:1}); w.on('message',x=>console.log('got',x));}
if(m=='5'){console.log(require('path').resolve('C:/PROGRA~1/MICROS~4/RESOUR~1/APP/EXTENS~1/MS-VSC~1.JS-/SRC/HASH.JS')); console.log(require('url').pathToFileURL('C:/WORK/WK.JS').href);}
