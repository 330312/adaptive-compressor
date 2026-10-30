// node generators/reproduce.mjs suite/A-2.in，也可选择 suite、adversarial 等整组。
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {spawnSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {generate} from './adversarial.mjs';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
const selection=process.argv[2];
if(!selection){console.log('指定文件或数据族，例如 suite/A-2.in、adversarial、stress、literature、validation、controls、performance、time-validation、candidate-validation、selection-validation、confirmation-validation、final-validation。');process.exit(0);}
const cases=JSON.parse(fs.readFileSync(new URL('cases.json',import.meta.url)));
const selected=cases.filter(c=>c.file===selection||c.file.startsWith(selection+'/'));
if(!selected.length)throw Error('找不到参数：'+selection);
for(const c of selected){
    const output=path.join(root,'data/local',c.file),m=c.params;
    fs.mkdirSync(path.dirname(output),{recursive:true});
    if(c.type==='strong'){
        const exe=path.join(root,process.platform==='win32'?'generators/bin/synthetic.exe':'generators/bin/synthetic');
        const args=['--group',m.group,'--mode',m.mode,'--n',String(m.n),'--options',String(m.options),
            '--seed',m.seed,'--cases',String(m.cases),'--slack-ppm',String(m.slackPpm),'--scale',String(m.scale),'--out',output];
        if(m.mode==='extreme-hard')args.push('--jitter-ppm',String(m.jitterPpm));
        const r=spawnSync(exe,args,{cwd:root,stdio:'inherit',windowsHide:true});
        if(r.error)throw r.error;if(r.status!==0)throw Error('生成失败：'+c.file);
    }else generate(m,path.dirname(output));
    const check=spawnSync(process.execPath,[path.join(root,'generators/check.mjs'),output],{cwd:root,encoding:'utf8',windowsHide:true});
    if(check.status!==0)throw Error(check.stderr);
    const hash=createHash('sha256');for await(const chunk of fs.createReadStream(output))hash.update(chunk);
    if(hash.digest('hex')!==c.sha256)throw Error('输入 SHA256 不符：'+c.file);
    console.log(c.file+': witness valid, SHA256 matched');
}
