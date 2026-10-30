"""Time the submission and validate it with the supplied official Python checker.

Run from the repository root; checks and input parsing are outside the timed process.
"""
import argparse
import hashlib
import json
import platform
import subprocess
import sys
import time
from fractions import Fraction
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
PACKAGE = ROOT / 'contestant_v1_2_r1'
sys.path.insert(0, str(PACKAGE / 'tools'))
from common import load_cases, parse_output, evaluate
from checker import score


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--timeout', type=float, default=2)
    parser.add_argument('--optimization-runs', type=int, default=3)
    args = parser.parse_args()
    if args.optimization_runs < 1:
        parser.error('--optimization-runs must be positive')
    executable = args.executable.resolve()
    manifest = json.loads((PACKAGE / 'tests/public_manifest.json').read_text())
    weights = {r['id']: Fraction(r['quality_weight']) for r in
               json.loads((PACKAGE / 'tests/public_weights.json').read_text())}
    results = []
    output_dir = ROOT / 'data/local/latest-report/outputs'
    output_dir.mkdir(parents=True, exist_ok=True)
    for run_id in range(1, args.optimization_runs + 1):
        for row in manifest:
            if run_id > 1 and row['suite'] != 'optimization':
                continue
            inp = PACKAGE / 'tests' / row['suite'] / (row['id'] + '.in')
            output = output_dir / (row['id'] + f'.{run_id}.out')
            item = dict(id=row['id'], suite=row['suite'], n=row['N'],
                        run=run_id, valid=False)
            start = time.perf_counter()
            try:
                with inp.open('rb') as fi, output.open('wb') as fo:
                    run = subprocess.run([str(executable)], stdin=fi, stdout=fo,
                                         stderr=subprocess.PIPE, timeout=args.timeout)
                item['elapsed_ms'] = round((time.perf_counter() - start) * 1000, 3)
                if run.returncode:
                    raise ValueError(f'exit {run.returncode}: {run.stderr.decode(errors="replace")}')
                parsed = list(parse_output(output, load_cases(inp)))
                if len(parsed) != 1:
                    raise ValueError('expected one case')
                case, choices = parsed[0]
                key = evaluate(case, choices)
                item.update(valid=True, J=str(key[0]), stored_bytes=str(key[1]),
                            compress_ns=str(key[2]), restore_ns=str(key[3]),
                            capacity_slack=str(case.capacity-key[1]),
                            time_slack=str(case.budget-key[2]))
                if row['suite'] == 'optimization':
                    ratio = score(key[0], int(row['Jbase']), int(row['Jtarget']))
                    points = 50 * weights[row['id']] * ratio
                    item.update(Jbase=row['Jbase'], Jtarget=row['Jtarget'],
                                target_status=row['target_status'], ratio=float(ratio),
                                points_exact=str(points), points=float(points),
                                at_or_below_target=key[0] <= int(row['Jtarget']))
            except (OSError, ValueError, subprocess.TimeoutExpired) as exc:
                item['error'] = str(exc)
                item.setdefault('elapsed_ms', round((time.perf_counter()-start)*1000, 3))
            results.append(item)
            print(f"{run_id} {row['id']}: {'AC' if item['valid'] else 'FAIL'} {item['elapsed_ms']}ms", flush=True)
    scores = []
    for run_id in range(1, args.optimization_runs + 1):
        total = sum((Fraction(r.get('points_exact', '0')) for r in results
                     if r['suite'] == 'optimization' and r['run'] == run_id), Fraction(0))
        scores.append(dict(run=run_id, points=float(total), points_exact=str(total)))
    report = dict(commit=subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip(),
                  platform=platform.platform(), python=platform.python_version(),
                  executable_sha256=hashlib.sha256(executable.read_bytes()).hexdigest(),
                  submission_sha256=hashlib.sha256((PACKAGE/'submission.cpp').read_bytes()).hexdigest(),
                  timeout_seconds=args.timeout, optimization_scores=scores,
                  valid=sum(r['valid'] for r in results), total=len(results), cases=results,
                  note='Official checker functions; process wall time excludes checking. '
                       'No contest memory limit enforced. Hidden scores not estimated.')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
    print(json.dumps({k: report[k] for k in ('valid', 'total', 'optimization_scores')}, indent=2))
    return int(any(not r['valid'] for r in results))


if __name__ == '__main__':
    raise SystemExit(main())
