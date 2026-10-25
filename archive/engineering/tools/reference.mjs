// Independent BigInt implementation: no reuse of C++ normalization or scoring.
import fs from 'node:fs';
export function parse(text) {
  const tokens=text.trim().split(/\s+/);let at=0;
  const num=()=>{const s=tokens[at++];if(!/^\d+$/.test(s??''))throw Error('bad input token');return BigInt(s);};
  const small=()=>{const v=num();if(v>1000000n)throw Error('count too large');return Number(v);};
  const q=small(),cases=[];
  for(let c=0;c<q;c++) {
    const n=small(),capacity=num(),budget=num(),wr=num(),wc=num(),ws=num(),objects=[];
    const objectIds=new Set();
    for(let i=0;i<n;i++) {
      const id=num(),type=small(),original=num(),freq=num(),priority=num(),latency=num(),m=small(),options=[];
      if(objectIds.has(String(id))||type>5||m<1||m>10)throw Error('invalid object');objectIds.add(String(id));
      const ids=new Set();
      for(let j=0;j<m;j++) {
        const oid=num(),k=small();if(k>2||ids.has(String(oid)))throw Error('invalid option');ids.add(String(oid));
        let size=original,time=0n,restore=0n,prev=0n,valid=true;
        for(let z=0;z<k;z++) {
          const alg=num(),input=num(),out=num(),t=num(),d=num();
          valid=valid&&alg>=1n&&alg<=3n&&alg!==prev&&input===size;
          prev=alg;size=out;time+=t;restore+=d;
        }
        options.push({id:oid,size,time,restore,cost:wr*priority*freq*restore+wc*time+ws*size,valid:valid&&restore<=latency});
      }
      objects.push({id,options});
    }
    cases.push({capacity,budget,objects});
  }
  if(at!==tokens.length)throw Error('trailing input');return cases;
}
export function score(p,ids) {
  if(ids.length!==p.objects.length)throw Error('wrong decision count');
  let size=0n,time=0n,restore=0n,cost=0n;
  p.objects.forEach((obj,i)=>{
    const o=obj.options.find(o=>o.id===ids[i]);
    if(!o?.valid)throw Error(`object ${obj.id}: missing/illegal option ${ids[i]}`);
    size+=o.size;time+=o.time;restore+=o.restore;cost+=o.cost;
  });
  if(size>p.capacity||time>p.budget)throw Error('global budget exceeded');
  return [cost,size,time,restore,...ids];
}
export function compare(a,b) {
  for(let i=0;i<a.length;i++)if(a[i]!==b[i])return a[i]<b[i]?-1:1;return 0;
}
export function validate(cases,output) {
  const lines=output.trim().split(/\r?\n/);let at=0;
  const scores=cases.map((p,c)=>{
    if(lines[at++]!==`Case #${c+1}:`)throw Error('wrong Case header');
    const ids=p.objects.map(obj=>{
      const fields=(lines[at++]??'').trim().split(/\s+/);
      if(fields.length!==2||!fields.every(x=>/^\d+$/.test(x))||BigInt(fields[0])!==obj.id)throw Error('wrong object order or malformed output');
      return BigInt(fields[1]);
    });return score(p,ids);
  });
  if(at!==lines.length)throw Error('extra output');return scores;
}
export function oracle(p) {
  let best=null,ids=[];
  function dfs(i,s,t) {
    if(s>p.capacity||t>p.budget)return;
    if(i===p.objects.length){const v=score(p,ids);if(!best||compare(v,best)<0)best=v;return;}
    for(const o of p.objects[i].options)if(o.valid){ids.push(o.id);dfs(i+1,s+o.size,t+o.time);ids.pop();}
  }
  dfs(0,0n,0n);return best;
}
export function read(path){return fs.readFileSync(path,'utf8');}
