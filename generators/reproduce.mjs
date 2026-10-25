// 从生成参数恢复数据，不把数 GB 的大输入提交进 Git。
// node generators/reproduce.mjs suite/A-2.in [--out-dir build/reproduced]
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {ROOT,at,executable} from '../tools/paths.mjs';
const args=process.argv.slice(2),selection=args.shift();
let output=at('data/generated');
if(args.length){if(args.length!==2||args[0]!=='--out-dir')throw Error('可选参数：--out-dir 路径');output=at(args[1]);}
if(!selection){console.log('选择 suite、extreme、extreme20 或具体文件，例如 suite/A-2.in。\n整组可能生成数百 MB 数据；建议先指定单个文件。');process.exit(0);}
function* recipes(dir){for(const e of fs.readdirSync(dir,{withFileTypes:true})){const p=path.join(dir,e.name);if(e.isDirectory())yield*recipes(p);else if(p.endsWith('.in.meta.json'))yield p;}}
const manifest=JSON.parse(fs.readFileSync(at('data/manifest.json'))).inputs;
const nameOf=p=>path.relative(at('data/recipes'),p).split(path.sep).join('/').slice(0,-10);
const files=[...recipes(at('data/recipes'))].filter(p=>{
    const rel=nameOf(p);
    return rel===selection||rel.startsWith(selection+'/');
});
if(!files.length)throw Error('找不到配方：'+selection);
for(const file of files){
    const m=JSON.parse(fs.readFileSync(file)),rel=nameOf(file);
    const out=path.join(output,rel);
    fs.mkdirSync(path.dirname(out),{recursive:true});
    const cli=['--group',m.group,'--mode',m.mode,'--n',String(m.n),'--options',String(m.options),'--seed',m.seed,
        '--cases',String(m.cases.length),'--slack-ppm',String(m.slackPpm),'--scale',String(m.scale),'--out',out];
    if(m.mode==='extreme-hard')cli.push('--jitter-ppm',String(m.cases[0].jitterPpm));
    const r=spawnSync(executable('gen_strong'),cli,{cwd:ROOT,stdio:'inherit',windowsHide:true});
    if(r.error)throw r.error;if(r.status!==0)throw Error('生成失败：'+rel);
    const check=spawnSync(process.execPath,[at('tools/validate_gen.mjs'),out],{cwd:ROOT,encoding:'utf8',windowsHide:true});
    if(check.status!==0)throw Error(check.stderr);
    const hash=createHash('sha256');for await(const chunk of fs.createReadStream(out))hash.update(chunk);
    const expected=manifest.find(x=>x.file==='data/generated/'+rel);
    if(expected&&hash.digest('hex')!==expected.sha256)throw Error('与历史输入 SHA256 不符：'+rel);
    console.log(rel+': witness valid, input SHA256 matched');
}
