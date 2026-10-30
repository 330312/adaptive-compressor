// node generators/adversarial.mjs [--family generalization]：只生成并校验见证。
// 只构造和测试数据，不修改求解器。每份输入均附带独立校验过的可行见证。
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {fileURLToPath} from 'node:url';
const ROOT=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
const at=rel=>path.resolve(ROOT,rel);

const dir=at('data/local/adversarial');
// 固定的 32 位随机数发生器，保证重新生成的输入逐字节相同。
function random(seed) {
    let x = seed >>> 0;
    return () => { x ^= x << 13; x ^= x >>> 17; x ^= x << 5; return x >>> 0; };
}
const cases=JSON.parse(fs.readFileSync(new URL('cases.json',import.meta.url)));
export const configs=cases.filter(c=>c.file.startsWith('adversarial/')).map(c=>c.params);
const chains = [[], [1], [2], [3], [1,2], [1,3], [2,1], [2,3], [3,1], [3,2]];
export function generate(c,destination=dir) {
    const rnd = random(c.seed);
    const unit = c.slope ? 1000n : 1n;
    // bits 调整数值跨度，用于检查组合数相同、数值精度不同时的表现。
    if(c.bits!==undefined && (!Number.isInteger(c.bits)||c.bits<8||c.bits>60))throw Error('bits: 8..60');
    const base=c.bits===undefined?1000000000000n:1n<<BigInt(c.bits);
    const original = base/unit, objects = [];
    const numerator=BigInt(c.ratio?.[0]??c.slope??1),denominator=BigInt(c.ratio?.[1]??1);
    if(numerator<=0n||denominator<=0n)throw Error('资源比例必须为正');
    const shuffle=a=>{for(let i=a.length-1;i>0;--i){const j=rnd()%(i+1);[a[i],a[j]]=[a[j],a[i]];}return a;};
    let capacity = 0n, budget = 0n;
    for (let i=0; i<c.n; ++i) {
        const size=c.varySize?original*BigInt(8+rnd()%9)/8n:original;
        const count=i<(c.fixed||0)?1:c.varyOptions&&c.m>1?2+rnd()%(c.m-1):c.m;
        const opts = [{w:0n, t:0n}];
        for (let j=1; j<count; ++j) {
            // 两次取随机数，避免只随机低 32 位。这里所有单项和预算均在 int64 内。
            const range=c.varySize?size*unit:base;
            const w = (range/10n + (BigInt(rnd()) * 4294967296n + BigInt(rnd())) % (range*4n/5n))/unit;
            const extra=c.overhead && j>=2 ? 1+rnd()%c.overhead : 0;
            const t = (c.independent?(range/10n+(BigInt(rnd())*4294967296n+BigInt(rnd()))%(range*4n/5n))/unit
                :numerator*w/denominator)+BigInt(c.jitter ? rnd()%(c.jitter+1) : 0)+BigInt(extra);
            opts.push({w,t});
        }
        const pick = rnd()%(c.overhead?Math.min(2,opts.length):opts.length);
        const ids=c.permute?shuffle(opts.map((_,j)=>7+j*13)):opts.map((_,j)=>j);
        const order=c.permute?shuffle(opts.map((_,j)=>j)):opts.map((_,j)=>j);
        const freq=c.costs?1+rnd()%100:1,priority=c.costs?1+rnd()%10:1;
        if(c.costs)opts.forEach((o,j)=>{o.d=j?1+rnd()%100:0;if(j===pick)o.d=Math.min(o.d,50);});
        objects.push({opts,pick,size,ids,order,freq,priority,id:c.permute?3+i*17:i+1});
        capacity += size-opts[pick].w;
        budget += opts[pick].t;
    }
    capacity += BigInt(c.slack || 0);
    budget += BigInt(c.slack || 0);
    // resourceScale 同时缩放空间、压缩时间和 Wr，保持目标排序与可行性等价。
    const factor=BigInt(c.resourceScale??1),maxInt=9223372036854775807n;
    const weights=(c.weights??[1,2,1]).map(BigInt);weights[0]*=factor;
    if(factor<=0n || capacity*factor>maxInt || budget*factor>maxInt || weights.some(w=>w>maxInt)
        || objects.some(o=>o.size*factor>maxInt || o.opts.some(x=>x.t*factor>maxInt)))throw Error('数值超出 int64');
    const input = ['1', `${c.n} ${capacity*factor} ${budget*factor} ${weights.join(' ')}`];
    const witness = ['Case #1:'];
    if(c.permute)shuffle(objects);
    objects.forEach(({opts,pick,size,ids,order,freq,priority,id}) => {
        input.push(`${id} 1 ${size*factor} ${freq} ${priority} ${c.costs?50:100} ${opts.length}`);
        witness.push(`${id} ${ids[pick]}`);
        order.forEach(j => {
            const {w,t,d}=opts[j];
            const chain = chains[j];
            input.push(`${ids[j]} ${chain.length}`);
            let src = size, used = 0n,restore=0;
            chain.forEach((alg,k) => {
                const last = k===chain.length-1;
                const dst = last ? size-w : size-w/2n;
                const ct = last ? t-used : t/2n;
                const rt=c.costs?(last?d-restore:Math.floor(d/2)):1;
                input.push(`${alg} ${src*factor} ${dst*factor} ${ct*factor} ${rt}`);
                src=dst; used+=ct;restore+=rt;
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
        const file=generate(c,at('data/local/'+family));
        const check=spawnSync(process.execPath,[at('generators/check.mjs'),file],{cwd:ROOT,encoding:'utf8',windowsHide:true});
        if(check.status!==0)throw Error(check.stderr);
        result.push({...c,sha256:createHash('sha256').update(fs.readFileSync(file)).digest('hex')});
        console.log(c.name+': generated, witness valid');
    }
    fs.writeFileSync(at('data/local/'+family+'/generation.json'),JSON.stringify(result,null,2)+'\n');
}
