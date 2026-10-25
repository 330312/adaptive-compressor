// Small-case differential checks, deterministic reproduction and rejected CLI cases.
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {parse,validate} from './reference.mjs';
import {ROOT,at,executable} from './paths.mjs';
const exe=executable('gen_strong'),dir=at('data/generated/checks');fs.mkdirSync(dir,{recursive:true});
let tested=0;
function run(args,expected=0){const r=spawnSync(exe,args,{cwd:ROOT,windowsHide:true,encoding:'utf8',timeout:30000});if(r.status!==expected)throw Error(`unexpected status ${r.status}: ${r.stderr}`);return r;}
for(const group of ['A','B','C','D','E','F'])for(const mode of ['auto','balanced','ties','extreme','extreme-hard'])for(const options of [1,group<='C'?4:10]){
  if(mode.startsWith('extreme')&&options===1)continue;
  const out=path.join(dir,`${group}-${mode}-${options}.in`),args=['--group',group,'--n','7','--options',String(options),'--cases','2','--seed','1234567','--mode',mode,'--out',out];
  run(args);const text=fs.readFileSync(out,'utf8'),p=parse(text),w=fs.readFileSync(out+'.witness.out','utf8');validate(p,w);
  for(const instance of p)for(const obj of instance.objects){
    if(group<='C' && obj.options.length>4)throw Error('group candidate limit');
    if(mode==='extreme'){
      const raw=obj.options.find(o=>o.id===7n),slow=obj.options.find(o=>o.id===26n),fast=obj.options.find(o=>o.id===45n);
      if(!obj.options.every(o=>o.valid)||slow.size*1000n>raw.size||slow.time<20n*raw.size||fast.size*10000n<9900n*raw.size||fast.time>raw.size/10000n)throw Error('extreme ranges or latency');
      for(const mid of obj.options.filter(o=>o.id>=64n)){
        if(mid.size<=slow.size||mid.size>=fast.size||mid.time<=fast.time||mid.time>=slow.time)throw Error('middle outside extremes');
      }
    }
    if(mode==='extreme-hard'){
      const raw=obj.options.find(o=>o.time===0n),slow=obj.options.find(o=>o.size*1000n<=raw.size);
      if(!obj.options.every(o=>o.valid)||!slow||slow.time<20n*raw.size)throw Error('hard extremes');
      const fast=obj.options.find(o=>o.time>0n&&o.time<=raw.size/10000n);
      if(!fast||fast.size+fast.time!==raw.size)throw Error('hard fast balance');
      const mids=obj.options.filter(o=>o!==raw&&o!==slow&&o!==fast);
      for(const mid of mids){
        const saved=raw.size-mid.size,noise=saved*100n/1000000n;
        if(mid.time<saved-noise||mid.time>saved+noise)throw Error('hard jitter bounds');
      }
    }
  }
  if(mode==='balanced'||mode==='ties'||mode.startsWith('extreme'))for(const [i,s]of validate(p,w).entries())if(s[1]!==p[i].capacity||s[2]!==p[i].budget)throw Error('budgets not tight');
  const meta=fs.readFileSync(out+'.meta.json','utf8');run(args);
  if(fs.readFileSync(out,'utf8')!==text||fs.readFileSync(out+'.witness.out','utf8')!==w||fs.readFileSync(out+'.meta.json','utf8')!==meta)throw Error('nondeterministic generation');
  tested++;
}
for(const args of [['--n','0'],['--group','A','--n','21'],['--group','C','--options','10'],['--slack-ppm','1000001'],['--scale','1001'],['--mode','unknown'],['--n','-1'],['--seed','abc'],['--mode','extreme','--options','3'],['--out',path.join(dir,'same'),'--witness',path.join(dir,'same')]])run(args,1);
// Verify stdout protocol without shell redirection/encoding changes.
const out=path.join(dir,'stdout.witness.out');const r=run(['--group','A','--n','1','--witness',out]);validate(parse(r.stdout),fs.readFileSync(out,'utf8'));
console.log(JSON.stringify({passed:true,smallConfigurations:tested,cases:tested*2,invalidArgumentChecks:10,deterministicReplay:true}));
for(const jitter of [0,1,1000,10000]){
  const r=run(['--mode','extreme-hard','--n','7','--jitter-ppm',String(jitter)]),p=parse(r.stdout);
  for(const instance of p)for(const obj of instance.objects){
    const raw=obj.options.find(o=>o.time===0n);
    for(const mid of obj.options.filter(o=>o.size*100n>=raw.size*15n&&o.size*100n<=raw.size*85n)){
      const saved=raw.size-mid.size,noise=saved*BigInt(jitter)/1000000n;
      if(mid.time<saved-noise||mid.time>saved+noise)throw Error('configured jitter bounds');
    }
  }
}
run(['--mode','extreme-hard','--jitter-ppm','100001'],1);
run(['--mode','extreme','--jitter-ppm','0'],1);
console.log('hard jitter checks passed: 4 configurations, 2 invalid arguments');
