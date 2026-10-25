// 所有工具按脚本位置定位仓库，不依赖启动时的工作目录。
import path from 'node:path';
import {fileURLToPath} from 'node:url';
export const ROOT=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
export const sources={
    baseline:'algorithms/baseline.cpp',
    dp:'algorithms/baseline_dp.cpp',
    beam:'algorithms/baseline_beam.cpp',
    face:'algorithms/archive/baseline_hybrid_face.cpp',
    hybrid:'algorithms/baseline_hybrid.cpp',
    gen_simple:'generators/gen_simple.cpp',
    gen_strong:'generators/gen_strong.cpp',
};
export const at=rel=>path.resolve(ROOT,rel);
export function executable(name){
    if(!Object.hasOwn(sources,name))throw Error('未知程序：'+name);
    return at('build/'+name+(process.platform==='win32'?'.exe':''));
}
