// 使用文件描述符传输输入输出，避免 PowerShell 编码变化，也不把大文件读入内存。
// node tools/run.mjs --solver hybrid --input data/sample.in --out build/sample.out
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {ROOT,at,executable} from './paths.mjs';
const args=process.argv.slice(2),options={solver:'hybrid'},forward=[];
for(let i=0;i<args.length;++i){
    if(args[i]==='--'){forward.push(...args.slice(i+1));break;}
    const key=args[i].replace(/^--/,'');
    if(!['solver','input','out'].includes(key)||!args[i+1])throw Error('参数：--solver 名称 --input 输入 --out 输出 [-- 求解器参数]');
    options[key]=args[++i];
}
const input=options.input?fs.openSync(at(options.input),'r'):0;
let output=1;
if(options.out){fs.mkdirSync(path.dirname(at(options.out)),{recursive:true});output=fs.openSync(at(options.out),'w');}
try{
    const r=spawnSync(executable(options.solver),forward,{cwd:ROOT,stdio:[input,output,'inherit'],windowsHide:true});
    if(r.error)throw r.error;
    process.exitCode=r.status??1;
}finally{if(input!==0)fs.closeSync(input);if(output!==1)fs.closeSync(output);}
