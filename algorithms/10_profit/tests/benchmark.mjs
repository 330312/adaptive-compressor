// 生成并运行本轮对抗数据。可传入第二个程序，在同一批输入上比较。
// node algorithms/10_profit/tests/benchmark.mjs ./solver.exe [./before.exe] [--family literature] [--limit-ms 2000]
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../../..');
const args=process.argv.slice(2);
let family='stress',limitMs=2000;const solverArgs=[];
for(let i=0;i<args.length;){
    if(args[i]==='--family'){
        if(!args[i+1])throw Error('--family 缺少数据族');
        family=args[i+1];args.splice(i,2);
    }else if(['--limit-ms','--search-ms','--beam-ms'].includes(args[i])){
        if(!/^\d+$/.test(args[i+1]??''))throw Error(args[i]+' 需要非负整数');
        if(args[i]==='--limit-ms'){limitMs=Number(args[i+1]);args.splice(i,2);}
        else solverArgs.push(...args.splice(i,2));
    }else if(['--no-mod','--no-regret','--no-price-cut','--no-shortlist','--pair','--no-pair',
        '--simple-cuts','--no-simple-cuts','--schedule','--no-schedule','--low-hash','--no-low-hash',
        '--small-shortlist','--large-shortlist'].includes(args[i]))solverArgs.push(...args.splice(i,1));
    else ++i;
}
if(args.length<1||args.length>2)throw Error('参数：solver [another_solver]');
const solvers=args.map(s=>path.resolve(s));
const cases=JSON.parse(fs.readFileSync(new URL('cases.json',import.meta.url)))
    .filter(c=>c.file.startsWith(family+'/'));
if(!cases.length)throw Error('找不到数据族：'+family);
const results=[];
let failed=false;
for(const c of cases){
    const file=path.join(root,'data/local',c.file);
    // 统一复现入口，同时检查可行见证和 SHA256；兼容两种生成器。
    const witness=spawnSync(process.execPath,[path.join(root,'generators/reproduce.mjs'),c.file],
        {encoding:'utf8',windowsHide:true});
    if(witness.status!==0)throw Error(witness.stderr);
    const row={file:c.file,runs:[]};
    for(let i=0;i<solvers.length;++i){
        const output=file+'.solver'+i+'.out';
        const inputFd=fs.openSync(file,'r'),outputFd=fs.openSync(output,'w');
        const start=performance.now();
        let run;
        try{
            run=spawnSync(solvers[i],['--stats',...(i===0?solverArgs:[])],{stdio:[inputFd,outputFd,'pipe'],
                encoding:'utf8',windowsHide:true,...(limitMs?{timeout:limitMs}:{})});
        }finally{fs.closeSync(inputFd);fs.closeSync(outputFd);}
        if(run.error && run.error.code!=='ETIMEDOUT')throw run.error;
        const ms=Math.round(performance.now()-start);
        const timedOut=run.error?.code==='ETIMEDOUT';
        const timeExceeded=timedOut || (limitMs>0 && ms>limitMs);
        let valid=false;
        if(run.status===0){
            const check=spawnSync(process.execPath,[path.join(root,'generators/check.mjs'),file,output],
                {encoding:'utf8',windowsHide:true});
            // 非法输出与没找到解分开处理：前者直接中止，不能当作普通搜索失败。
            if(check.status!==0)throw Error('非法输出：'+c.file+'\n'+check.stderr);
            valid=true;
        }
        if(!valid || timeExceeded)failed=true;
        row.runs.push({solver:solvers[i],valid,exitCode:run.status,ms,timeLimitMs:limitMs,
            timedOut,timeExceeded,stats:run.stderr?.trim(),error:run.error?.message});
    }
    results.push(row);
    console.log(c.file+': '+row.runs.map(r=>(r.timeExceeded?'超时':r.valid?'通过':'未找到')+' '+r.ms+'ms').join(' / '));
}
const report=path.join(root,'data/local',family,'results.json');
fs.writeFileSync(report,JSON.stringify(results,null,2)+'\n');
for(let i=0;i<solvers.length;++i)
    console.log(solvers[i]+': '+results.filter(r=>r.runs[i].valid&&!r.runs[i].timeExceeded).length+'/'+results.length);
console.log('记录：'+report);
if(failed)process.exitCode=1;
