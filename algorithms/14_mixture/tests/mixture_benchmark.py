"""Independent mixture families and exact two-count targets. Never scans or reads official data."""
import argparse
import hashlib
import json
import math
import random
import subprocess
import sys
import time
from pathlib import Path

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
sys.path.insert(0,str(ROOT/'contestant_v1_2_r1/tools'))
from common import Case,Object,option,write_input,load_cases,parse_output,evaluate


def generate(path,family,n,seed):
    rng=random.Random(seed)
    space_unit=rng.choice([1,3,11]);time_unit=rng.choice([1,2,7])
    a_s=rng.randint(2,15);b_s=rng.randint(2,15);b_t=rng.randint(1,10)
    a_t=(a_s*b_t+b_s-1)//b_s+rng.randint(1,8)
    balanced=family.startswith('balanced_')
    eligibility=family.removeprefix('balanced_')
    if balanced:
        a_s=rng.randint(257,3000);b_s=rng.randint(257,3000)
        while math.gcd(a_s,b_s)!=1:b_s=rng.randint(257,3000)
        a_t=a_s;b_t=b_s
    gain=rng.randint(80,300);loss=rng.randint(1,max(1,gain*b_s//a_s//2))
    A=[a_s*space_unit,-a_t*time_unit,-gain]
    B=[-b_s*space_unit,b_t*time_unit,loss]
    if rng.randrange(2):A[0],A[1]=A[1],A[0];B[0],B[1]=B[1],B[0]
    weights=(rng.randint(1000,1000000),rng.randint(0,7),rng.randint(0,7))
    frequency,priority=rng.randint(1,9),rng.randint(1,5)
    while (weights[0]*frequency*priority*A[2]+weights[1]*A[1]+weights[2]*A[0]>=0
           or weights[0]*frequency*priority*B[2]+weights[1]*B[1]+weights[2]*B[0]<=0):
        weights=(rng.randint(1000,1000000),rng.randint(0,7),rng.randint(0,7))
    masks=[]
    for i in range(n):
        if eligibility in ('shared','jitter'):mask=3
        elif eligibility=='disjoint':mask=1 if i%2 else 2
        else:mask=1+i%3
        masks.append(mask)
    rng.shuffle(masks)
    ids=rng.sample(range(1,10**9),n)
    objects=[];capacity=budget=base_cost=0
    for i,mask in enumerate(masks):
        s=rng.randint(1000,2000)*space_unit+max(abs(A[0]),abs(B[0]))
        t=rng.randint(1000,2000)*time_unit+max(abs(A[1]),abs(B[1]));d=rng.randint(5000,5100)
        capacity+=s;budget+=t
        base_cost+=weights[0]*frequency*priority*d+weights[1]*t+weights[2]*s
        oids=rng.sample(range(1,10**8),4)
        opts=[option(oids[0],10**12),option(oids[1],10**12,[(1,10**12,s,t,d)])]
        for bit,delta,algorithm,oid in [(1,A,2,oids[2]),(2,B,3,oids[3])]:
            if mask&bit:
                ds,dt,dd=delta
                if eligibility=='jitter' and rng.randrange(5)==0:
                    ds+=rng.choice([-1,1]);dt+=rng.choice([-1,1])
                opts.append(option(oid,10**12,[(algorithm,10**12,s+ds,t+dt,d+dd)]))
        rng.shuffle(opts)
        objects.append(Object(ids[i],rng.randrange(6),10**12,frequency,priority,2000000000,oids[1],opts))
    slack_s=rng.randint(0,20);slack_t=rng.randint(0,20)
    if balanced:slack_s=slack_t=0
    capacity+=slack_s;budget+=slack_t
    case=Case(capacity,budget,*weights,objects)
    write_input(path,[case])
    na=sum(bool(x&1) for x in masks);nb=sum(bool(x&2) for x in masks)
    union=sum(bool(x&3) for x in masks)
    ac=weights[0]*frequency*priority*A[2]+weights[1]*A[1]+weights[2]*A[0]
    bc=weights[0]*frequency*priority*B[2]+weights[1]*B[1]+weights[2]*B[0]
    assert ac<0 and bc>0
    best_delta=0;best_x=best_y=0
    if eligibility!='jitter':
        # Exhaust x globally; y has an exact integer interval. B has positive cost,
        # so its least feasible y is optimal for each fixed x. No solver code is reused.
        for x in range(na+1):
            low,high=0,min(nb,union-x)
            for aa,bb,slack in [(A[0],B[0],slack_s),(A[1],B[1],slack_t)]:
                rhs=slack-aa*x
                if bb>0:high=min(high,rhs//bb)
                elif bb<0:low=max(low,-(rhs//(-bb)))
                elif rhs<0:high=-1
            if low<=high and ac*x+bc*low<best_delta:
                best_delta=ac*x+bc*low;best_x,best_y=x,low
        # Construct a real assignment and independently recompute its target J.
        choices=[o.fallback for o in objects];selected=set();left=best_x
        for shared in [False,True]:
            for i,mask in enumerate(masks):
                if left and mask&1 and bool(mask&2)==shared:
                    choices[i]=next(p.id for p in objects[i].options if p.stages and p.stages[0][0]==2)
                    selected.add(i);left-=1
        assert left==0
        left=best_y
        for i,mask in enumerate(masks):
            if left and mask&2 and i not in selected:
                choices[i]=next(p.id for p in objects[i].options if p.stages and p.stages[0][0]==3)
                left-=1
        assert left==0 and evaluate(case,choices)[0]==base_cost+best_delta
    return dict(seed=seed,n=n,family=family,weights=weights,delta_A=A,delta_B=B,
                eligible_A=na,eligible_B=nb,eligible_union=union,
                fallback_J=str(base_cost),target_J=None if eligibility=='jitter' else str(base_cost+best_delta),
                target_status='unknown after per-object perturbation' if eligibility=='jitter' else 'exact complete two-count model with assignment witness')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--split',choices=['development','holdout'],required=True)
    parser.add_argument('--seed',type=int,required=True)
    parser.add_argument('--runs',type=int,default=3)
    parser.add_argument('--focus-balanced',action='store_true')
    args=parser.parse_args()
    sizes=[64,1024,12000] if args.split=='development' else [97,1536,20000]
    specs=[(family,n) for family in ['shared','disjoint','partial'] for n in sizes]
    specs += [('jitter',sizes[-1])]
    if args.split=='holdout':specs += [('shared',100000),('partial',100000),('jitter',1536)]
    if args.focus_balanced:
        sizes=[97,4096,40000]
        specs=[(family,n) for family in ['balanced_shared','balanced_partial'] for n in sizes]
        specs += [('balanced_jitter',20000)]
        if args.split=='holdout':
            specs += [('balanced_shared',100000),('balanced_partial',100000),
                      ('shared',1536),('disjoint',1536),('partial',20000),('jitter',1536)]
    folder=ROOT/'data/local'/f'mixture_{args.split}_{args.seed}'
    folder.mkdir(parents=True,exist_ok=True)
    report=dict(split=args.split,seed=args.seed,runs=args.runs,timeout_seconds=2,
                source='independent generated mixtures only; no official dataset access',
                build=json.loads((HERE.parent/'local/build.json').read_text()),cases=[])
    for index,(family,n) in enumerate(specs):
        path=folder/f'{family}_{n}.in'
        row=generate(path,family,n,args.seed+100*index)
        row.update(input_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),executions=[])
        case,=load_cases(path)
        fallback=evaluate(case,[o.fallback for o in case.objects])
        for repeat in range(args.runs):
            labels=['v13','v14'] if (index+repeat)%2==0 else ['v14','v13']
            for label in labels:
                output=folder/f'{family}_{n}_{label}_{repeat}.out'
                start=time.perf_counter();item=dict(variant=label,repetition=repeat,valid=False)
                try:
                    with path.open('rb') as source,output.open('wb') as dest:
                        run=subprocess.run([str(HERE.parent/'local'/(label+'.exe'))],stdin=source,stdout=dest,
                                           stderr=subprocess.PIPE,timeout=2)
                    item['seconds']=time.perf_counter()-start
                    if run.returncode:raise ValueError(f'exit {run.returncode}: {run.stderr[:300]!r}')
                    _,choices=next(iter(parse_output(output,[case])));key=evaluate(case,choices)
                    if key>fallback:raise ValueError('worse than fallback')
                    if row['target_J'] is not None and key[0]<int(row['target_J']):raise ValueError('beats purported exact target: oracle needs investigation')
                    item.update(valid=True,J=str(key[0]))
                    if row['target_J'] is not None:
                        item['target_reached']=key[0]==int(row['target_J'])
                except (OSError,ValueError,subprocess.TimeoutExpired) as error:
                    item.update(error=str(error),seconds=time.perf_counter()-start)
                row['executions'].append(item)
            print(f'{index+1}/{len(specs)} {family} N={n} repeat={repeat+1}: '+str(row['executions'][-2:]),flush=True)
        report['cases'].append(row)
        report['end_to_end_wall_over_budget']={label:sum(x['seconds']>2 for row in report['cases'] for x in row['executions'] if x['variant']==label) for label in ['v13','v14']}
        (HERE.parent/'results'/f'14_mixture_{args.split}_s{args.seed}.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    return int(any(not x['valid'] for row in report['cases'] for x in row['executions'] if x['variant']=='v14'))


if __name__=='__main__':raise SystemExit(main())
