#!/usr/bin/env python3
"""Run a local executable on public tests. This is not a contest sandbox."""
import argparse, json, subprocess, tempfile
from fractions import Fraction
from pathlib import Path
from common import load_cases, parse_output, evaluate
from checker import score

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('executable', type=Path)
    p.add_argument('--suite', choices=['all', 'optimization', 'practice'], default='optimization')
    p.add_argument('--timeout', type=float, default=10, help='local seconds per input, default 10')
    p.add_argument('--report', type=Path)
    a = p.parse_args()
    root = Path(__file__).resolve().parents[1]
    rows = json.loads((root/'tests/public_manifest.json').read_text())
    weights = {r['id']: Fraction(r['quality_weight']) for r in
               json.loads((root/'tests/public_weights.json').read_text())}
    points = Fraction(0); results = []
    for row in rows:
        if a.suite != 'all' and row['suite'] != a.suite: continue
        inp = root/'tests'/row['suite']/(row['id']+'.in')
        item = dict(id=row['id'], suite=row['suite'], valid=False)
        try:
            with tempfile.TemporaryDirectory() as tmp:
                output = Path(tmp)/'candidate.out'
                with inp.open('rb') as fi, output.open('wb') as fo:
                    run = subprocess.run([str(a.executable.resolve())], stdin=fi, stdout=fo,
                                         stderr=subprocess.PIPE, timeout=a.timeout)
                if run.returncode: raise ValueError('program exited with '+str(run.returncode))
                parsed = list(parse_output(output, load_cases(inp)))
                if len(parsed) != 1: raise ValueError('expected Q=1')
                c, choices = parsed[0]
                key = evaluate(c, choices)
                item.update(valid=True, J=str(key[0]))
                if row['suite'] == 'optimization':
                    ratio = score(key[0], int(row['Jbase']), int(row['Jtarget']))
                    points += 50*weights[row['id']]*ratio
                    item['optimization_ratio_exact'] = str(ratio)
        except (OSError, ValueError, subprocess.TimeoutExpired) as e:
            item['error'] = str(e)
        results.append(item)
        print(row['id'], 'AC' if item['valid'] else 'REJECT')
    report = dict(valid=sum(x['valid'] for x in results), total=len(results),
                  public_quality_points_out_of_15=float(points),
                  public_quality_points_exact=str(points),
                  note='Practice has no optimization weight; hidden 35/50 quality points are not estimated. '
                       'Local runner does not enforce contest memory limits.', cases=results)
    if a.suite == 'practice':
        report.pop('public_quality_points_out_of_15'); report.pop('public_quality_points_exact')
    if a.report:
        a.report.write_text(json.dumps(report, ensure_ascii=False, indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='cases'}, ensure_ascii=False, indent=2))
    return int(any(not x['valid'] for x in results))
if __name__ == '__main__':
    raise SystemExit(main())
