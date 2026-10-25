// Run from the workspace root: node generators/extreme20.mjs
import fs from 'node:fs';
import path from 'node:path';
import {spawn} from 'node:child_process';
import {createHash} from 'node:crypto';
import {ROOT,at,executable} from '../tools/paths.mjs';

const dir=at('data/generated/extreme20');
fs.mkdirSync(dir,{recursive:true});
const run=(exe,args)=>new Promise((resolve,reject)=>{
  const p=spawn(exe,args,{cwd:ROOT,windowsHide:true});let stdout='',stderr='';
  p.stdout.on('data',s=>stdout+=s);p.stderr.on('data',s=>stderr+=s);
  p.on('error',reject);p.on('close',code=>code===0?resolve(stdout):reject(Error(`${exe}: ${code}\n${stderr}`)));
});
const digest=async file=>{
  const h=createHash('sha256');for await(const b of fs.createReadStream(file))h.update(b);return h.digest('hex');
};
const configs=[];
for(const jitter of [10000,1000,100,1,0])for(const scale of [1,10,100,1000]){
  const index=configs.length+1;
  configs.push({index,file:`hard-${String(index).padStart(2,'0')}.in`,n:100000,options:10,jitterPpm:jitter,scale,seed:2026102500+index});
}
const results=[];let next=0;
async function worker(){
  while(next<configs.length){
    const c=configs[next++],out=path.join(dir,c.file);
    const args=['--group','E','--mode','extreme-hard','--n',String(c.n),'--options','10','--seed',String(c.seed),'--scale',String(c.scale),'--jitter-ppm',String(c.jitterPpm),'--slack-ppm','0','--out',out];
    await run(executable('gen_strong'),args);
    const validation=JSON.parse(await run(process.execPath,[at('tools/validate_gen.mjs'),out]));
    const meta=JSON.parse(fs.readFileSync(out+'.meta.json','utf8'));
    results.push({...c,bytes:fs.statSync(out).size,sha256:await digest(out),stats:meta.cases[0],validation});
    results.sort((a,b)=>a.index-b.index);
    fs.writeFileSync(path.join(dir,'manifest.json'),JSON.stringify({complete:results.length===20,groups:results.length,results},null,2)+'\n');
    console.log(`validated ${c.file}: jitter=${c.jitterPpm} scale=${c.scale} random=${meta.cases[0].uniformRandomPassed}/128 middle=${meta.cases[0].middleRandomPassed}/128 (${results.length}/20)`);
  }
}
await Promise.all([worker(),worker()]);
const summary={groups:results.length,objects:results.reduce((n,c)=>n+c.n,0),options:results.reduce((n,c)=>n+c.n*c.options,0),inputBytes:results.reduce((n,c)=>n+c.bytes,0),allValid:results.every(c=>c.validation.valid),uniformRandomPassed:results.reduce((n,c)=>n+c.stats.uniformRandomPassed,0),middleRandomPassed:results.reduce((n,c)=>n+c.stats.middleRandomPassed,0),samplesPerFamily:results.length*128};
fs.writeFileSync(path.join(dir,'summary.json'),JSON.stringify(summary,null,2)+'\n');
console.log(JSON.stringify(summary));
