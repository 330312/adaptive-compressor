// node tools/build.mjs [hybrid gen_strong | all]
import fs from 'node:fs';
import {spawnSync} from 'node:child_process';
import {ROOT,at,sources,executable} from './paths.mjs';
let names=process.argv.slice(2);
if(!names.length)names=['hybrid','gen_strong'];
if(names.includes('all'))names=Object.keys(sources);
fs.mkdirSync(at('build'),{recursive:true});
for(const name of names){
    const exe=executable(name);
    const r=spawnSync(process.env.CXX||'g++',['-std=c++17','-O2','-Wall','-Wextra',sources[name],'-o',exe],
        {cwd:ROOT,stdio:'inherit',windowsHide:true});
    if(r.error)throw r.error;
    if(r.status!==0)process.exit(r.status||1);
    console.log('built '+name);
}
