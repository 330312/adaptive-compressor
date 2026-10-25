import fs from 'node:fs';
import {pathToFileURL} from 'node:url';
export function random(seed) {
  // Mulberry32 avoids the low-bit/modulo correlations of a simple LCG.
  let x=seed>>>0;
  return n=>{x=(x+0x6D2B79F5)|0;let t=Math.imul(x^(x>>>15),1|x);t^=t+Math.imul(t^(t>>>7),61|t);return ((t^(t>>>14))>>>0)%n;};
}
export function generate(n,seed=1,m=4,kind='mixed') {
  const rng=random(seed),lines=[];let capacity=0,budget=0;
  for(let i=0;i<n;i++) {
    const original=100+rng(900),freq=rng(20),priority=1+rng(5),latency=30+rng(60);
    let opts=[{size:original,time:0,text:`${90+rng(5)} 0`}];
    for(let j=1;j<m;j++) {
      const size=1+rng(original),t=1+rng(100),d=rng(30);
      if(j%2===0) {
        const middle=Math.max(size,Math.floor(original*0.8));
        opts.push({size,time:t,text:`${j*7} 2\n1 ${original} ${middle} ${Math.floor(t/2)} ${Math.floor(d/2)}\n2 ${middle} ${size} ${t-Math.floor(t/2)} ${d-Math.floor(d/2)}`});
      }else opts.push({size,time:t,text:`${j*7} 1\n${1+j%3} ${original} ${size} ${t} ${d}`});
    }
    // Plant a witness. Budgets may be tight, but feasibility is known by construction.
    let witness=opts[rng(opts.length)];
    if(kind==='tight')witness=opts.reduce((a,b)=>a.size<b.size?a:b);
    if(kind==='coupled')witness=opts.reduce((a,b)=>a.size+4*a.time<b.size+4*b.time?a:b);
    capacity+=witness.size;budget+=witness.time;
    lines.push(`${1000+i*3} ${rng(6)} ${original} ${freq} ${priority} ${latency} ${m}`, ...opts.map(o=>o.text));
  }
  if(kind==='loose'){capacity*=2;budget*=2;}
  if(kind==='space'){budget*=3;}
  if(kind==='time'){capacity*=2;}
  const weights=kind==='ties'?'0 0 0':`${rng(4)} ${rng(5)} ${rng(5)}`;
  return `1\n${n} ${capacity} ${budget} ${weights}\n${lines.join('\n')}\n`;
}
if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href) {
  const [path,n='8',seed='1',m='4',kind='mixed']=process.argv.slice(2);
  if(!path)throw Error('usage: node tools/generate.mjs output.in N seed options kind');
  if(!Number.isInteger(+n)||+n<1||+n>100000||!Number.isInteger(+m)||+m<1||+m>10)throw Error('bad dimensions');
  fs.writeFileSync(path,generate(+n,+seed,+m,kind));
}
