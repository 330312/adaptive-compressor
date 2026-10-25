import path from 'node:path';
import fs from 'node:fs';
import {spawnSync} from 'node:child_process';
import {parse,validate,oracle,compare} from './reference.mjs';
const exe=path.resolve(process.argv[2]??'build/solver.exe');let checks=0;
function check(ok,msg){checks++;if(!ok)throw Error(msg);}
const fixtures=[
  // Restore exactly on limit; a smaller, faster candidate exceeds restore limit.
  '1 5 5 1 1 1\n1 0 10 1 1 3 3\n0 0\n1 1\n1 10 5 5 3\n2 1\n2 10 1 1 4',
  // Invalid chain, repeated algorithm, invalid algorithm are filtered.
  '1 10 10 0 0 1\n1 0 10 1 1 10 5\n7 0\n1 2\n1 10 8 1 1\n2 7 1 1 1\n2 2\n1 10 8 1 1\n1 8 1 1 1\n3 1\n0 10 1 1 1\n4 1\n3 10 6 1 1',
  // Opposite stage order gives distinct results; must use actual final sizes.
  '1 4 8 0 0 1\n5 2 10 1 1 10 2\n8 2\n1 10 8 1 1\n2 8 4 1 1\n3 2\n2 10 7 1 1\n1 7 3 1 1',
  // All-zero weights; restore then numeric ID tie break.
  '1 10 10 0 0 0\n2 1 10 0 0 10 3\n9 1\n1 10 5 2 1\n2 1\n2 10 5 2 1\n1 1\n3 10 5 2 2',
  // Exact zero budgets and original size.
  '1 0 0 0 0 0\n0 0 0 0 0 0 1\n0 0',
  // Objective exceeds int64, within int128.
  '1 5 10 1000000000 1000000000 1000000000\n1 1 10 1000000000 1000000000 1000000000 2\n0 0\n1 1\n1 10 5 1 1000000000',
  // Raw not available: candidate zero must not be invented.
  '1 6 5 1 1 1\n88 5 10 1 1 5 1\n37 1\n2 10 6 5 5',
  // Global ties resolve by the first differing optionId in input object order.
  '2 10 10 0 0 0\n9 0 10 0 0 10 2\n8 1\n1 10 4 6 1\n2 1\n2 10 6 4 1\n1 0 10 0 0 10 2\n1 1\n1 10 6 4 1\n7 1\n2 10 4 6 1'
];
for(const raw of fixtures)for(const method of ['exact','dp','auto']) {
  const input=`1\n${raw}\n`,p=parse(input)[0],opt=oracle(p);
  const run=spawnSync(exe,['--method',method,'--ms','10000'],{input,encoding:'utf8'});
  check(run.status===0,`${method}: ${run.stderr}`);
  check(compare(validate([p],run.stdout)[0],opt)===0,'wrong exact answer');
}
const sample=fs.readFileSync('data/sample.in','utf8');
const official=fs.readFileSync('data/sample.out','utf8');validate(parse(sample),official);checks++;
for(const bad of [official+'garbage\n',official.replace('1 1','1 0'),official.replace('2 2','1 2'),official.replace('Case #1:','case 1')]) {
  let rejected=false;try{validate(parse(sample),bad);}catch{rejected=true;}check(rejected,'checker accepted invalid output');
}
const invalid=[
  '1\n1 0 0 1 1 1\n1 0 10 1 1 0 1\n0 0',
  '1\n1 1 1 1 1 1\n1 0 1 1 1 0 1\n0 1\n1 1',
  '1\n1 1 1 1 1 1\n1 0 1 1 1 0 2\n0 0\n0 0',
  '1\n1 1 1 1000000000000000000 1 1\n1 0 1 1000000000000000000 1000000000000000000 1000000000000000000 1\n1 1\n1 1 1 1 1000000000000000000'
];
for(const input of invalid){const run=spawnSync(exe,[],{input,encoding:'utf8'});check(run.status!==0&&run.stdout==='','must refuse without partial output');}
// First case valid, second invalid: no partial Case #1 output is allowed.
const multi='2\n'+fixtures[0]+'\n'+invalid[0].split('\n').slice(1).join('\n');
const run=spawnSync(exe,[],{input:multi,encoding:'utf8'});check(run.status!==0&&run.stdout==='','partial output');
console.log(`${checks} regression checks passed`);
fs.mkdirSync('reports',{recursive:true});fs.writeFileSync('reports/regression.json',JSON.stringify({checks,passed:true},null,2));
