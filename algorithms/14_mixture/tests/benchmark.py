"""Paired, rotating comparisons on fresh synthetic data; no public data or targets."""
import argparse
import hashlib
import importlib.util
import json
import subprocess
import sys
import time
from fractions import Fraction
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT/'contestant_v1_2_r1/tools'))
from common import load_cases, parse_output, evaluate

spec = importlib.util.spec_from_file_location('generator', ROOT/'algorithms/10_profit/tests/compare.py')
generator = importlib.util.module_from_spec(spec)
spec.loader.exec_module(generator)


def summarize_medians(metadata):
    """Report one observation per input as well as individual repeated runs."""
    summary = {}
    def median(values):
        values = sorted(values)
        k = len(values)//2
        return Fraction(values[k]) if len(values)%2 else Fraction(values[k-1]+values[k], 2)
    for reference in ['v13', 'v11']:
        counts = dict(improved=0, equal=0, worse=0, incomplete_cases=0)
        families = {}
        changes = []
        for row in metadata['cases']:
            a = [x for x in row['executions'] if x['variant']==reference]
            b = [x for x in row['executions'] if x['variant']=='v14']
            if len(a)!=metadata['runs'] or len(b)!=metadata['runs'] or not all(x['valid'] for x in a+b):
                counts['incomplete_cases'] += 1
                continue
            av, bv = median([int(x['J']) for x in a]), median([int(x['J']) for x in b])
            category = 'improved' if bv<av else 'worse' if bv>av else 'equal'
            counts[category] += 1
            by_family = families.setdefault(row['family'], dict(improved=0, equal=0, worse=0))
            by_family[category] += 1
            if av:
                changes.append(float((bv-av)/av))
        counts.update(max_relative_improvement=max([0]+[-x for x in changes]),
                      max_relative_regression=max([0]+changes), by_family=families)
        summary[reference] = counts
    metadata['summary_by_median_J'] = summary
    metadata['timing'] = {label: dict(
        executions=sum(x['variant']==label for row in metadata['cases'] for x in row['executions']),
        invalid=sum(x['variant']==label and not x['valid'] for row in metadata['cases'] for x in row['executions']),
        max_seconds=max(x['seconds'] for row in metadata['cases'] for x in row['executions'] if x['variant']==label))
        for label in ['v13', 'v11', 'v14']}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--split', choices=['development', 'holdout'], required=True)
    parser.add_argument('--seed', type=int, required=True)
    parser.add_argument('--runs', type=int, default=3)
    args = parser.parse_args()
    folder = ROOT/'data/local'/f'objective_{args.split}_{args.seed}'
    folder.mkdir(parents=True, exist_ok=True)
    sizes = [64, 512, 4096] if args.split == 'development' else [96, 768, 6000]
    cases = [(family, n, args.seed+k*100+j) for k, family in enumerate(
        ['independent', 'tradeoff', 'cross', 'cooperative', 'integral']) for j, n in enumerate(sizes)]
    if args.split == 'holdout':
        cases += [('independent', 100000, args.seed+10000), ('cooperative', 100000, args.seed+10001)]
    labels = ['v13', 'v11', 'v14']
    metadata = dict(split=args.split, seed=args.seed, runs=args.runs, timeout_seconds=2,
                    build=json.loads((HERE.parent/'local/build.json').read_text()),
                    execution_order='rotate by case and repetition; serial execution',
                    source='independent generator; no public inputs or targets', cases=[])
    for index, (family, n, seed) in enumerate(cases):
        path = folder/f'{family}_{n}.in'
        generator.generate(path, family, n, seed)
        case, = load_cases(path)
        fallback = evaluate(case, [o.fallback for o in case.objects])
        row = dict(family=family, n=n, seed=seed,
                   input_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                   fallback_J=str(fallback[0]), executions=[])
        for repeat in range(args.runs):
            shift = (index+repeat) % len(labels)
            for label in labels[shift:]+labels[:shift]:
                exe = HERE.parent/'local'/(label+'.exe')
                output = folder/f'{family}_{n}_{label}_r{repeat}.out'
                item = dict(variant=label, repetition=repeat, valid=False)
                start = time.perf_counter()
                try:
                    with path.open('rb') as source, output.open('wb') as dest:
                        run = subprocess.run([str(exe)], stdin=source, stdout=dest,
                                             stderr=subprocess.PIPE, timeout=2)
                    item['seconds'] = time.perf_counter()-start
                    if run.returncode:
                        raise ValueError(f'exit {run.returncode}: {run.stderr[:300]!r}')
                    parsed = list(parse_output(output, [case]))
                    if len(parsed) != 1:
                        raise ValueError('wrong output case count')
                    key = evaluate(case, parsed[0][1])
                    if key > fallback:
                        raise ValueError('worse than fallback under complete tie-breaking')
                    item.update(valid=True, J=str(key[0]),
                                complete_key=[str(x) for x in key[:4]])
                except (OSError, ValueError, subprocess.TimeoutExpired) as error:
                    item.update(error=str(error), seconds=time.perf_counter()-start)
                row['executions'].append(item)
            print(f'{index+1}/{len(cases)} {family} N={n} repeat={repeat+1}: '+
                  ' '.join(f'{x["variant"]}={x.get("J", x.get("error"))}'
                           for x in row['executions'][-3:]), flush=True)
        metadata['cases'].append(row)
        # Persist after each case so interrupted experiments remain inspectable.
        (folder/'results.json').write_text(json.dumps(metadata, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
    summary = {}
    for reference in ['v13', 'v11']:
        counts = dict(improved=0, equal=0, worse=0, invalid_candidate=0, invalid_reference=0)
        changes = []
        for row in metadata['cases']:
            for repeat in range(args.runs):
                pair = {x['variant']: x for x in row['executions'] if x['repetition'] == repeat}
                a, b = pair[reference], pair['v14']
                counts['invalid_reference'] += not a['valid']
                counts['invalid_candidate'] += not b['valid']
                if a['valid'] and b['valid']:
                    delta = int(b['J'])-int(a['J'])
                    counts['improved' if delta < 0 else 'worse' if delta > 0 else 'equal'] += 1
                    if int(a['J']):
                        changes.append(delta/int(a['J']))
        counts['max_relative_improvement'] = max([0]+[-x for x in changes])
        counts['max_relative_regression'] = max([0]+changes)
        summary[reference] = counts
    metadata['summary'] = summary
    summarize_medians(metadata)
    report = HERE.parent/'results'/f'14_{args.split}_s{args.seed}.json'
    report.write_text(json.dumps(metadata, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(summary), flush=True)
    return int(any(not x['valid'] for row in metadata['cases'] for x in row['executions'] if x['variant']=='v14'))


if __name__ == '__main__':
    raise SystemExit(main())
