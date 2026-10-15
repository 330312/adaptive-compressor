import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {parse,validate,oracle,compare} from './reference.mjs';
import {generate} from './generate.mjs';
const exe=path.resolve(process.argv[2]??'build/solver.exe');
const count=Number(process.argv[3]??200),rows=[];
for(const method of ['exact','dp','auto','greedy','dual']) {
  let failures=0,optimal=0,maxGap=0,totalGap=0;
  for(let seed=1;seed<=count;seed++) {
    const input=generate(1+seed%7,seed,2+seed%3,seed%5===0?'ties':'mixed');
    const cases=parse(input),opt=oracle(cases[0]);if(!opt)throw Error('generator lost witness');
    const run=spawnSync(exe,['--method',method,'--ms','10000'],{input,encoding:'utf8',timeout:15000});
    try {
      if(run.status!==0)throw Error(run.stderr||String(run.error));
      const actual=validate(cases,run.stdout)[0];
      const cmp=compare(actual,opt);if(cmp<0)throw Error('oracle contradiction');
      if((method==='exact'||method==='dp'||method==='auto')&&cmp!==0)throw Error('exact/tie mismatch');
      if(cmp===0)optimal++;
      const gap=Number(actual[0]-opt[0])/Math.max(1,Number(opt[0]));maxGap=Math.max(maxGap,gap);totalGap+=gap;
    } catch(e) {
      failures++;
      fs.mkdirSync('reports',{recursive:true});fs.writeFileSync(`reports/failure-${method}-${seed}.in`,input);
      fs.writeFileSync(`reports/failure-${method}-${seed}.txt`,String(e));
      if(method==='exact'||method==='dp'||method==='auto')throw e;
    }
  }
  rows.push({method,cases:count,failures,optimal,maxGap,meanGapAmongValid:totalGap/Math.max(1,count-failures)});
}
fs.mkdirSync('reports',{recursive:true});fs.writeFileSync('reports/fuzz.json',JSON.stringify(rows,null,2));
console.table(rows);
