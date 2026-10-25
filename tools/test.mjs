// node tools/test.mjs [smoke|oracle|fixtures|generated] [--solver hybrid] [--repeat 1]
// fixtures/generated 包含已知未解难例；任何失败均如实记录并返回非零状态。
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {ROOT,at,executable,sources} from './paths.mjs';
import {parse,validate,oracle,compare} from './reference.mjs';
import {buildSmall} from '../generators/random_small.mjs';
const args=process.argv.slice(2),mode=args.shift()||'smoke';
let solver='hybrid',repeat=1,search=null,family=null;
for(let i=0;i<args.length;++i){
    if(args[i]==='--solver')solver=args[++i];
    else if(args[i]==='--repeat')repeat=Number(args[++i]);
    else if(args[i]==='--search-ms')search=args[++i];
    else if(args[i]==='--family')family=args[++i];
    else throw Error('未知参数：'+args[i]);
}
if(!Number.isInteger(repeat)||repeat<1||repeat>100)throw Error('repeat 范围：1..100');
const exe=executable(solver),solverArgs=search===null?[]:['--search-ms',search];
const outDir=at('reports/local/'+mode);fs.mkdirSync(outDir,{recursive:true});
const report={solver,mode,args:solverArgs,sourceSha256:createHash('sha256').update(fs.readFileSync(at(sources[solver]))).digest('hex'),runs:[]};
function record(row){
    report.runs.push(row);
    if(mode!=='oracle'||!row.valid||report.runs.length%40===0)
        console.log(`${row.name}: ${row.valid?'PASS':'FAIL'} ${row.ms}ms`);
}
if(mode==='oracle'){
    for(let i=0;i<240;++i){
        let input=buildSmall(1+i%7,1+(i*13)%7);
        if(i%4===0){const lines=input.trim().split('\n'),head=lines[1].split(' ');head.splice(3,3,'0','0','0');lines[1]=head.join(' ');input=lines.join('\n')+'\n';}
        const cases=parse(input),best=oracle(cases[0]),start=performance.now();
        const r=spawnSync(exe,solverArgs,{cwd:ROOT,input,encoding:'utf8',windowsHide:true,timeout:60000});
        let valid=false,error=r.error?.message||null;
        if(r.status===0){try{valid=compare(validate(cases,r.stdout)[0],best)===0;if(!valid)error='与精确最优或决胜规则不一致';}catch(e){error=e.message;}}
        record({name:'oracle-'+i,valid,ms:Math.round(performance.now()-start),error,exit:r.status});
    }
}else{
    function* inputs(dir){for(const entry of fs.readdirSync(dir,{withFileTypes:true})){const p=path.join(dir,entry.name);if(entry.isDirectory())yield*inputs(p);else if(p.endsWith('.in'))yield p;}}
    let files;
    if(mode==='smoke')files=['data/sample.in','data/fixtures/checks/A-ties-4.in','data/fixtures/adversarial/small9_perturbed.in'].map(at);
    else if(mode==='fixtures'||mode==='generated'){
        if(family&&!/^[a-zA-Z0-9_-]+$/.test(family))throw Error('family 只能是数据族名称');
        files=[...inputs(at('data/'+mode+(family?'/'+family:'')))].sort();
    }
    else throw Error('模式：smoke、oracle、fixtures、generated');
    for(const file of files)for(let trial=1;trial<=repeat;++trial){
        const name=path.relative(ROOT,file).replaceAll('\\','/'),stem=name.replaceAll('/','__')+'.'+trial;
        const output=path.join(outDir,stem+'.out'),start=performance.now();
        const fd=fs.openSync(file,'r'),out=fs.openSync(output,'w');
        let r;
        try{r=spawnSync(exe,solverArgs,{cwd:ROOT,stdio:[fd,out,'pipe'],encoding:'utf8',windowsHide:true,timeout:60000});}
        finally{fs.closeSync(fd);fs.closeSync(out);}
        const ms=Math.round(performance.now()-start);
        let valid=false,error=r.error?.message||null,check=null;
        if(r.status===0){
            const v=spawnSync(process.execPath,[at('tools/validate_gen.mjs'),file,output],{cwd:ROOT,encoding:'utf8',windowsHide:true,timeout:60000});
            valid=v.status===0;if(valid)check=JSON.parse(v.stdout);else error=v.stderr;
        }
        record({name,trial,valid,ms,exit:r.status,stderr:r.stderr,error,check,output:path.relative(ROOT,output).replaceAll('\\','/')});
    }
}
report.summary={passed:report.runs.filter(r=>r.valid).length,total:report.runs.length};
fs.writeFileSync(path.join(outDir,'results.json'),JSON.stringify(report,null,2)+'\n');
console.log(JSON.stringify(report.summary));
if(report.summary.passed!==report.summary.total)process.exitCode=1;
