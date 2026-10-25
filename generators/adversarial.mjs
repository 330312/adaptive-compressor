// node generators/adversarial.mjs [--family generalization]：只生成并校验见证。
// 只构造和测试数据，不修改求解器。每份输入均附带独立校验过的可行见证。
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {fileURLToPath} from 'node:url';
const ROOT=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
const at=rel=>path.resolve(ROOT,rel);

const dir=at('generated/adversarial');
// 固定的 32 位随机数发生器，保证重新生成的输入逐字节相同。
function random(seed) {
    let x = seed >>> 0;
    return () => { x ^= x << 13; x ^= x >>> 17; x ^= x << 5; return x >>> 0; };
}
const cases=JSON.parse(fs.readFileSync(new URL('cases.json',import.meta.url)));
export const configs=cases.filter(c=>c.file.startsWith('adversarial/')).map(c=>c.params);
const chains = [[], [1], [2], [3], [1,2], [1,3], [2,1], [2,3], [3,1], [3,2]];
export function generate(c,destination=dir) {
    const rnd = random(c.seed), slope = BigInt(c.slope || 1);
    const unit = c.slope ? 1000n : 1n;
    const original = 1000000000000n/unit, objects = [];
    let capacity = 0n, budget = 0n;
    for (let i=0; i<c.n; ++i) {
        const opts = [{w:0n, t:0n}];
        for (let j=1; j<(i<(c.fixed||0) ? 1 : c.m); ++j) {
            // 两次取随机数，避免只随机低 32 位。这里所有单项和预算均在 int64 内。
            const w = (100000000000n + (BigInt(rnd()) * 4294967296n + BigInt(rnd())) % 800000000000n)/unit;
            const t = slope*w + BigInt(c.jitter ? rnd()%(c.jitter+1) : 0);
            opts.push({w,t});
        }
        const pick = rnd()%opts.length;
        objects.push({opts,pick});
        capacity += original-opts[pick].w;
        budget += opts[pick].t;
    }
    capacity += BigInt(c.slack || 0);
    budget += BigInt(c.slack || 0);
    const input = ['1', `${c.n} ${capacity} ${budget} 1 2 1`];
    const witness = ['Case #1:'];
    objects.forEach(({opts,pick},i) => {
        input.push(`${i+1} 1 ${original} 1 1 100 ${opts.length}`);
        witness.push(`${i+1} ${pick}`);
        opts.forEach(({w,t},j) => {
            const chain = chains[j];
            input.push(`${j} ${chain.length}`);
            let src = original, used = 0n;
            chain.forEach((alg,k) => {
                const last = k===chain.length-1;
                const dst = last ? original-w : original-w/2n;
                const ct = last ? t-used : t/2n;
                input.push(`${alg} ${src} ${dst} ${ct} 1`);
                src=dst; used+=ct;
            });
        });
    });
    const file=path.join(destination,c.name+'.in');
    fs.mkdirSync(destination,{recursive:true});
    fs.writeFileSync(file,input.join('\n')+'\n');
    fs.writeFileSync(file+'.witness.out',witness.join('\n')+'\n');
    return file;
}

if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url)){
    const args=process.argv.slice(2);
    const family=args.length===0?'adversarial':args[0]==='--family'?args[1]:null;
    if(!['adversarial','generalization'].includes(family))throw Error('参数：--family adversarial|generalization');
    const selected=family==='adversarial'?configs:cases.filter(c=>c.file.startsWith('generalization/')).map(c=>c.params);
    const result=[];
    for(const c of selected){
        const file=generate(c,at('generated/'+family));
        const check=spawnSync(process.execPath,[at('check.mjs'),file],{cwd:ROOT,encoding:'utf8',windowsHide:true});
        if(check.status!==0)throw Error(check.stderr);
        result.push({...c,sha256:createHash('sha256').update(fs.readFileSync(file)).digest('hex')});
        console.log(c.name+': generated, witness valid');
    }
    fs.writeFileSync(at('generated/'+family+'/generation.json'),JSON.stringify(result,null,2)+'\n');
}
