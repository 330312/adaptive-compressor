import {parse,validate,read} from './reference.mjs';
try {
  const [input,output]=process.argv.slice(2);
  if(!input||!output)throw Error('usage: node tools/validate.mjs input.in output.out');
  const scores=validate(parse(read(input)),read(output));
  console.log(JSON.stringify(scores.map((s,i)=>({case:i+1,cost:String(s[0]),size:String(s[1]),time:String(s[2]),restore:String(s[3])})),null,2));
}catch(e){console.error(e.message);process.exitCode=1;}
