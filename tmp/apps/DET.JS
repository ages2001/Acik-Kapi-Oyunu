const {spawn}=require('child_process'); const o=process.argv[2]||'d'; const opt={stdio:'ignore'}; if(o.includes('d'))opt.detached=true; if(o.includes('h'))opt.windowsHide=true; if(o.includes('e'))opt.env={AAA:'1',ELECTRON_RUN_AS_NODE:'1'};
const c=spawn(process.execPath,['-e','setTimeout(()=>{},25000)'],opt); console.log(o,'pid',c.pid); c.unref();
