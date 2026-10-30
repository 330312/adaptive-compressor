"""Compare frozen v13 and v14 on all supplied cohort cases, independently checking outputs."""
import argparse
import hashlib
import json
import subprocess
import sys
import time
from pathlib import Path

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
sys.path.insert(0,str(ROOT/'contestant_v1_2_r1/tools'))
from common import load_cases,parse_output,evaluate

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runs',type=int,default=3)
    args=parser.parse_args()
    folder=ROOT/'data/local/cohort_prices'
    folder.mkdir(parents=True,exist_ok=True)
    report=dict(runs=args.runs,timeout_seconds=2,
                metric='fraction of available improvement over fallback to the supplied target; not official score',
                build=json.loads((HERE.parent/'local/build.json').read_text()),cases=[])
    for index,path in enumerate(sorted((ROOT/'data/cohort').glob('*.in'))):
        case,=load_cases(path)
        fallback=evaluate(case,[o.fallback for o in case.objects])
        _,witness=next(iter(parse_output(path.with_suffix('.out'),[case])))
        target=evaluate(case,witness)
        row=dict(case=path.stem,n=len(case.objects),input_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                 fallback_J=str(fallback[0]),target_J=str(target[0]),executions=[])
        for repeat in range(args.runs):
            labels=['v13','v14'] if (index+repeat)%2==0 else ['v14','v13']
            for label in labels:
                output=folder/f'{path.stem}_{label}_r{repeat}.out'
                item=dict(variant=label,repetition=repeat,valid=False)
                start=time.perf_counter()
                try:
                    with path.open('rb') as source,output.open('wb') as dest:
                        run=subprocess.run([str(HERE.parent/'local'/(label+'.exe'))],stdin=source,stdout=dest,
                                           stderr=subprocess.PIPE,timeout=2)
                    item['seconds']=time.perf_counter()-start
                    if run.returncode:raise ValueError(f'exit {run.returncode}: {run.stderr[:200]!r}')
                    _,choices=next(iter(parse_output(output,[case])));key=evaluate(case,choices)
                    if key>fallback:raise ValueError('worse than fallback')
                    item.update(valid=True,J=str(key[0]),target_reached=key[0]<=target[0],
                                gain_fraction=float((fallback[0]-key[0])/(fallback[0]-target[0])))
                except (OSError,ValueError,subprocess.TimeoutExpired) as error:
                    item.update(error=str(error),seconds=time.perf_counter()-start)
                row['executions'].append(item)
            print(path.stem+f' repeat={repeat+1}: '+str(row['executions'][-2:]),flush=True)
        report['cases'].append(row)
        (HERE.parent/'results/14_cohort.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    return int(any(not x['valid'] for row in report['cases'] for x in row['executions'] if x['variant']=='v14'))

if __name__=='__main__':raise SystemExit(main())
