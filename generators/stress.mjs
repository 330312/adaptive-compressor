// 生成并运行本轮对抗数据。可传入第二个程序，在同一批输入上比较。
// node generators/stress.mjs ./solver.exe [./before.exe]
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {fileURLToPath} from 'node:url';
import {generate} from './adversarial.mjs';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
const args=process.argv.slice(2);
if(args.length<1||args.length>2)throw Error('参数：solver [another_solver]');
const solvers=args.map(s=>path.resolve(s));
const cases=JSON.parse(fs.readFileSync(new URL('cases.json',import.meta.url)))
    .filter(c=>c.file.startsWith('stress/'));
const results=[];
let failed=false;
for(const c of cases){
    const file=generate(c.params,path.join(root,'generated/stress'));
    const hash=createHash('sha256').update(fs.readFileSync(file)).digest('hex');
    if(hash!==c.sha256)throw Error('输入 SHA256 不符：'+c.file);
    const witness=spawnSync(process.execPath,[path.join(root,'check.mjs'),file],
        {encoding:'utf8',windowsHide:true});
    if(witness.status!==0)throw Error(witness.stderr);
    const row={file:c.file,runs:[]};
    for(let i=0;i<solvers.length;++i){
        const output=file+'.solver'+i+'.out';
        const inputFd=fs.openSync(file,'r'),outputFd=fs.openSync(output,'w');
        const start=performance.now();
        let run;
        try{
            run=spawnSync(solvers[i],['--stats'],{stdio:[inputFd,outputFd,'pipe'],
                encoding:'utf8',windowsHide:true,timeout:60000});
        }finally{fs.closeSync(inputFd);fs.closeSync(outputFd);}
        const ms=Math.round(performance.now()-start);
        let valid=false;
        if(run.status===0){
            const check=spawnSync(process.execPath,[path.join(root,'check.mjs'),file,output],
                {encoding:'utf8',windowsHide:true});
            // 非法输出与没找到解分开处理：前者直接中止，不能当作普通搜索失败。
            if(check.status!==0)throw Error('非法输出：'+c.file+'\n'+check.stderr);
            valid=true;
        }
        if(!valid)failed=true;
        row.runs.push({solver:solvers[i],valid,ms,stats:run.stderr?.trim(),error:run.error?.message});
    }
    results.push(row);
    console.log(c.file+': '+row.runs.map(r=>(r.valid?'通过':'未找到')+' '+r.ms+'ms').join(' / '));
}
const report=path.join(root,'generated/stress/results.json');
fs.writeFileSync(report,JSON.stringify(results,null,2)+'\n');
for(let i=0;i<solvers.length;++i)
    console.log(solvers[i]+': '+results.filter(r=>r.runs[i].valid).length+'/'+results.length);
console.log('记录：'+report);
if(failed)process.exitCode=1;
