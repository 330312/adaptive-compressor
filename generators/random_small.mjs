// 固定种子的小数据，供独立穷举对拍；含时延过滤、双阶段和不定候选数。
let seed=20261025;function rnd(n){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed%n;}
function build(n,m,large=false,variant=0){
 const objs=[],wr=large?3:1+rnd(5),wc=large?4:rnd(10),ws=large?2:rnd(5);let ps=0,pt=0;
 for(let i=0;i<n;i++){
  const original=large?1000:20+rnd(80),freq=1+rnd(10),priority=1+rnd(5),latency=large?100:1+rnd(25);
  const opts=[{id:0,s:original,t:0,d:0,st:[]}];
  for(let j=1;j<m;j++){
   const s=large?(j===1?100+rnd(200):100+rnd(800)):1+rnd(original);
   const t=large?(j===1?10+rnd(20):10+rnd(90)):rnd(25),d=large?rnd(50):rnd(35);
   const mid=Math.max(s,Math.floor(original*.9)),t1=Math.floor(t/2),d1=Math.floor(d/2);
   const st=rnd(2)?[[1,original,s,t,d]]:[[1,original,mid,t1,d1],[2,mid,s,t-t1,d-d1]];
   const cost=BigInt(wr)*BigInt(freq)*BigInt(priority)*BigInt(d)+BigInt(wc*t+ws*s);
   opts.push({id:j*3+1,s,t,d,st,cost});
  }
  opts[0].cost=BigInt(ws*original);
  const valid=opts.filter(o=>o.d<=latency),p=large?opts[1]:valid[rnd(valid.length)];ps+=p.s;pt+=p.t;
  objs.push({id:i*7+3,original,freq,priority,latency,opts});
 }
 const C=large?(variant?26000000:35000000):ps+rnd(10),B=large?(variant?2400000:3000000):pt+rnd(10);
 const lines=['1',`${n} ${C} ${B} ${wr} ${wc} ${ws}`];
 for(const o of objs){lines.push(`${o.id} 1 ${o.original} ${o.freq} ${o.priority} ${o.latency} ${m}`);for(const p of o.opts){lines.push(`${p.id} ${p.st.length}`);for(const st of p.st)lines.push(st.join(' '));}}
 return {input:lines.join('\n')+'\n',objs,C,B};
}

export function buildSmall(n,m){return build(n,m).input;}
