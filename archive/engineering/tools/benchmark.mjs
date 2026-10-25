import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {performance} from 'node:perf_hooks';
import {generate} from './generate.mjs';
import {parse,validate} from './reference.mjs';
const exe=path.resolve(process.argv[2]??'build/solver.exe'),n=Number(process.argv[3]??100000),repeats=Number(process.argv[4]??1),milliseconds=Number(process.argv[5]??1000),rows=[];
const kinds=(process.argv[6]??'mixed,space,time,loose,ties,tight,coupled').split(',');
const methods=(process.argv[7]??'greedy,dual,auto').split(',');
for(const kind of kinds)for(let seed=1;seed<=repeats;seed++) {
  const input=generate(n,seed,10,kind),cases=parse(input);
  for(const method of methods) {
    const begin=performance.now();const run=spawnSync(exe,['--method',method,'--ms',String(milliseconds)],{input,encoding:'utf8',timeout:30000,maxBuffer:64*1024*1024});
    const elapsedMs=performance.now()-begin;
    let valid=false,cost=null,error=run.stderr;
    try{if(run.status!==0)throw Error(run.stderr||String(run.error));const score=validate(cases,run.stdout)[0];valid=true;cost=String(score[0]);error=null;}catch(e){error=String(e);}
    rows.push({kind,seed,n,method,elapsedMs,valid,cost,error});console.log(rows.at(-1));
    if(!valid){fs.mkdirSync('reports',{recursive:true});fs.writeFileSync(`reports/benchmark-failure-${kind}-${seed}-${method}.in`,input);}
  }
}
fs.mkdirSync('reports',{recursive:true});fs.writeFileSync('reports/benchmark.json',JSON.stringify({environment:{platform:process.platform,arch:process.arch,node:process.version,milliseconds},rows},null,2));
if(rows.some(r=>!r.valid))process.exitCode=1;
