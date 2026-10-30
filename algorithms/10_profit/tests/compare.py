#!/usr/bin/env python3
"""独立合成输入对照；不读取官方测试、参考目标或逐例答案。输入和输出写入 data/local。"""
import argparse
import hashlib
import json
import random
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'contestant_v1_2_r1/tools'))
from common import load_cases, parse_output, evaluate

SEQUENCES = [(), (1,), (2,), (3,), (1, 2), (1, 3), (2, 1), (2, 3), (3, 1), (3, 2)]


def generate(path, family, n, seed):
    """直接生成逐阶段指标，用任意合法候选构成 fallback，再由其汇总量设双预算。"""
    rng = random.Random(seed)
    body = path.with_suffix('.body.tmp')
    capacity = budget = 0
    # cooperative 使用恢复时间表示目标代价，其余族混合三类代价。
    weights = (1, 0, 0) if family == 'cooperative' else (3, 1, 2)
    group = []
    with body.open('w', encoding='utf-8', newline='\n') as out:
        for i in range(n):
            original, frequency, priority = 10000, 1, 1
            metrics = [(original, 0, 0)]
            if family == 'cooperative':
                original = 10**12
                metrics = [(original, 0, 0)]
                if not group:
                    a, b = rng.randint(1, 3), rng.randint(1, 3)
                    helpers = []
                    for k in range(a+b):
                        release, cost = rng.randint(5, 70), rng.randint(1, 30)
                        helpers.append((100-release if k<a else 100,
                                        100 if k<a else 100-release, 1000+cost))
                    need_s = sum(100-s for s,t,d in helpers)
                    need_t = sum(100-t for s,t,d in helpers)
                    expense = sum(d-1000 for s,t,d in helpers)
                    group = [(100+need_s, 100+need_t, 1000-expense-rng.randint(1, 100))] + helpers
                metrics += [(100, 100, 1000), group.pop(0)]
                fallback = 1
            else:
                frequency, priority = rng.randint(0, 7), rng.randint(1, 5)
                m = rng.randint(4, 10)
                for j in range(1, m):
                    if family == 'independent':
                        s,t,d = rng.randint(50, 9000), rng.randint(0, 8000), rng.randint(0, 9000)
                    elif family == 'tradeoff':
                        s,t = rng.randint(100, 4000), rng.randint(100, 4000)
                        d = max(0, 100000-10*(s+t)+rng.randint(-1000, 1000))
                    elif family == 'cross':
                        s = rng.randint(100, 9000)
                        t,d = 10000-s+rng.randint(0, 200), rng.randint(0, 4000)
                    else:  # 大尺度整数与精确资源平衡，不按对象规模推断可解性质。
                        original = 10**12
                        s = rng.randint(1, 1000000)
                        t,d = 1000001-s, rng.randint(0, 100000)
                    metrics.append((s,t,d))
                metrics[0] = (original, 0, 0)
                fallback = rng.randrange(1, len(metrics))
            capacity += metrics[fallback][0]
            budget += metrics[fallback][1]
            ids = rng.sample(range(1, 10**8), len(metrics))
            # 对象编号非连续；ID 只影响合法输出和同目标决胜，不影响生成的资源关系。
            out.write(f'{n*17-i*17} {rng.randrange(6)} {original} {frequency} {priority} 2000000000 {len(metrics)} {ids[fallback]}\n')
            for j,(s,t,d) in enumerate(metrics):
                seq = SEQUENCES[j]
                out.write(f'{ids[j]} {len(seq)}\n')
                current = original
                for k,algorithm in enumerate(seq):
                    final = k == len(seq)-1
                    output = s if final else max(1, (original+s)//2)
                    out.write(f'{algorithm} {current} {output} {t if final else 0} {d if final else 0}\n')
                    current = output
    # 精确平衡族和多对象配合族保持紧预算，其余族有少量随机余量。
    if family not in ('cooperative', 'integral'):
        capacity += capacity*rng.randint(0, 20)//1000
        budget += budget*rng.randint(0, 20)//1000
    with path.open('w', encoding='utf-8', newline='\n') as out, body.open(encoding='utf-8') as source:
        out.write(f'1\n{n} {capacity} {budget} {weights[0]} {weights[1]} {weights[2]}\n')
        shutil.copyfileobj(source, out)
    body.unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('--split', choices=['development', 'holdout'], required=True)
    parser.add_argument('--seed-offset', type=int, default=0, help='使用独立新种子，避免复用此前验收样本')
    parser.add_argument('--reference2', type=Path, help='可选的第二个对照版本，使用同一批输入')
    args = parser.parse_args()
    suffix = f'_s{args.seed_offset}' if args.seed_offset else ''
    folder = ROOT / 'data/local' / ('incumbent_'+args.split+suffix)
    folder.mkdir(parents=True, exist_ok=True)
    families = ['independent', 'tradeoff', 'cross', 'cooperative', 'integral']
    sizes = [64, 512, 4096] if args.split == 'development' else [96, 768, 6000]
    seed_base = 301700 if args.split == 'development' else 807100
    specs = [(f,n,seed_base+100*k+j) for k,f in enumerate(families) for j,n in enumerate(sizes)]
    if args.split == 'holdout':
        specs += [('independent', 100000, 909001), ('cooperative', 100000, 909002)]
    specs = [(family,n,seed+args.seed_offset) for family,n,seed in specs]
    core = (ROOT/'algorithms/10_profit/10.cpp').read_bytes()
    metadata = dict(split=args.split, algorithm_sha256=hashlib.sha256(core).hexdigest(),
                    seed_offset=args.seed_offset,
                    reference_sha256=hashlib.sha256(args.reference.read_bytes()).hexdigest(),
                    candidate_sha256=hashlib.sha256(args.candidate.read_bytes()).hexdigest(),
                    execution_order='alternating by case',
                    cases=[], timeout_seconds=2, source='independently generated; no official test inputs')
    totals = dict(improved=0, equal=0, worse=0, invalid_reference=0, invalid_candidate=0)
    totals2 = dict(improved=0, equal=0, worse=0, invalid_reference=0, invalid_candidate=0)
    if args.reference2:
        metadata['reference2_sha256'] = hashlib.sha256(args.reference2.read_bytes()).hexdigest()
        metadata['execution_order'] = 'rotating three variants by case'
    for index,(family,n,seed) in enumerate(specs):
        path = folder/f'{family}_{n}.in'
        generate(path, family, n, seed)
        row = dict(family=family,n=n,seed=seed,input_sha256=hashlib.sha256(path.read_bytes()).hexdigest())
        order = [('reference', args.reference), ('candidate', args.candidate)]
        if args.reference2:
            order.append(('reference2', args.reference2))
            shift = index % 3
            order = order[shift:]+order[:shift]
        elif index % 2:
            order.reverse()
        for label,exe in order:
            output = folder/f'{family}_{n}_{label}.out'
            start = time.perf_counter()
            item = dict(valid=False)
            try:
                with path.open('rb') as source, output.open('wb') as dest:
                    run = subprocess.run([str(exe.resolve())], stdin=source, stdout=dest,
                                         stderr=subprocess.PIPE, timeout=2)
                item['elapsed_seconds'] = time.perf_counter()-start
                if run.returncode:
                    raise ValueError(f'exit {run.returncode}: {run.stderr[:300]!r}')
                # 只调用格式/可行性检查，不读取公开 manifest、权重或参考目标。
                cases = list(parse_output(output, load_cases(path)))
                assert len(cases) == 1
                case,choices = cases[0]
                key = evaluate(case, choices)
                fallback = evaluate(case, [o.fallback for o in case.objects])
                if key > fallback:
                    raise ValueError('solution is worse than designated feasible start')
                item.update(valid=True,J=str(key[0]),fallbackJ=str(fallback[0]))
            except (OSError, ValueError, subprocess.TimeoutExpired) as error:
                item['error'] = str(error)
            row[label] = item
        a,b = row['reference'],row['candidate']
        totals['invalid_reference'] += not a['valid']
        totals['invalid_candidate'] += not b['valid']
        if a['valid'] and b['valid']:
            change = int(b['J'])-int(a['J'])
            totals['improved' if change<0 else 'worse' if change>0 else 'equal'] += 1
        metadata['cases'].append(row)
        metadata['summary'] = totals
        if args.reference2:
            second = row['reference2']
            totals2['invalid_reference'] += not second['valid']
            totals2['invalid_candidate'] += not b['valid']
            if second['valid'] and b['valid']:
                change = int(b['J'])-int(second['J'])
                totals2['improved' if change<0 else 'worse' if change>0 else 'equal'] += 1
            metadata['secondary_summary'] = totals2
        (folder/'results.json').write_text(json.dumps(metadata, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
        print(f'{index+1}/{len(specs)} {family} N={n}: reference={a.get("J", a.get("error"))} candidate={b.get("J", b.get("error"))}', flush=True)
    print(json.dumps(totals), flush=True)
    if args.reference2:
        print('secondary reference: '+json.dumps(totals2), flush=True)
    return int(totals['invalid_candidate']>0)


if __name__ == '__main__':
    raise SystemExit(main())
