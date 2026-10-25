// Independent streaming BigInt checker for gen_strong output; does not load the full input.
import fs from 'node:fs';
const [input,witness=input+'.witness.out']=process.argv.slice(2);
if(!input)throw Error('usage: node code/validate_gen.mjs input.in [witness.out]');
async function* lines(file){
  let tail='';
  for await(const chunk of fs.createReadStream(file,{encoding:'utf8'})){
    const parts=(tail+chunk).split('\n');tail=parts.pop();
    for(const line of parts)yield line.endsWith('\r')?line.slice(0,-1):line;
  }
  if(tail)yield tail.endsWith('\r')?tail.slice(0,-1):tail;
}
const stream=lines(input),answers=lines(witness);
const check=(p,msg)=>{if(!p)throw Error(msg);};
const next=async it=>{const r=await it.next();check(!r.done,'unexpected EOF');return r.value;};
const numbers=async(it,count)=>{
  const text=await next(it);check(/^\d+( \d+)*$/.test(text),'invalid integer line');
  const a=text.split(' ').map(BigInt);check(a.length===count,'wrong field count');
  check(a.every(x=>x<=9223372036854775807n),'field exceeds int64');return a;
};
const [q]=await numbers(stream,1);const reports=[];
let meta=null;if(witness===input+'.witness.out'&&fs.existsSync(input+'.meta.json'))meta=JSON.parse(fs.readFileSync(input+'.meta.json','utf8'));
for(let c=1;c<=Number(q);c++){
  const [n,capacity,budget,wr,wc,ws]=await numbers(stream,6);
  check(n>=1n&&n<=100000n,'N out of bounds');
  check(await next(answers)===`Case #${c}:`,'wrong witness header');
  const objectIds=new Set();let size=0n,time=0n,restore=0n,cost=0n,stages=0,options=0,rejected=0;
  for(let i=0;i<Number(n);i++){
    const [id,type,original,freq,priority,latency,m]=await numbers(stream,7);
    check(type<=5n&&original>0n&&m>=1n&&m<=10n&&!objectIds.has(String(id)),'invalid object');objectIds.add(String(id));
    const [wid,choice]=await numbers(answers,2);check(wid===id,'object order');
    let found=false;const ids=new Set();
    for(let j=0;j<Number(m);j++){
      const [oid,k]=await numbers(stream,2);check(k<=2n&&!ids.has(String(oid)),'invalid option');ids.add(String(oid));
      let s=original,t=0n,d=0n,prev=0n;options++;
      for(let z=0;z<Number(k);z++){
        const [alg,src,dst,ct,dt]=await numbers(stream,5);
        check(alg>=1n&&alg<=3n&&alg!==prev&&src===s&&dst>0n,'invalid stage chain');
        s=dst;t+=ct;d+=dt;prev=alg;stages++;
      }
      if(d>latency)rejected++;
      if(oid===choice){
        check(d<=latency,'selected option exceeds latency');found=true;
        size+=s;time+=t;restore+=d;cost+=wr*priority*freq*d+wc*t+ws*s;
      }
    }
    check(found,'selected option missing');
  }
  check(size<=capacity&&time<=budget,'witness infeasible');
  if(meta){
    const s=meta.cases[c-1];check(s&&String(capacity)===s.capacity&&String(budget)===s.budget&&String(size)===s.witnessSize&&String(time)===s.witnessTime&&String(restore)===s.witnessRestore&&String(cost)===s.witnessCost&&rejected===s.latencyRejectedOptions&&options===s.totalOptions&&stages===s.totalStages,'metadata mismatch');
  }
  reports.push({case:c,n:Number(n),options,stages,latencyRejectedOptions:rejected,cost:String(cost),capacitySlack:String(capacity-size),timeSlack:String(budget-time)});
}
check((await stream.next()).done&&(await answers.next()).done,'trailing input/output');
console.log(JSON.stringify({valid:true,cases:reports},null,2));
