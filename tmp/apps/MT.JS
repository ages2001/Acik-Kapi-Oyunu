const fs=require('fs'); const p='C:/WORK/MT.TXT';
function s(t){const a=fs.statSync(p); console.log(t,a.mtimeMs,a.size, 'now',Date.now());}
fs.writeFileSync(p,'one'); s('after write'); s('again');
const fd=fs.openSync(p,'r+'); fs.writeSync(fd,'two'); let b=fs.fstatSync(fd); console.log('open handle',b.mtimeMs); fs.closeSync(fd); s('after second write');
setTimeout(()=>{s('3 s later'); fs.readdirSync('C:/WINNT31/SYSTEM32').slice(0,400).forEach(f=>{try{const h=fs.openSync('C:/WINNT31/SYSTEM32/'+f,'r'); fs.closeSync(h)}catch(e){}}); s('after 400 other files'); setTimeout(()=>s('later'),4000)},3000);
