"""Build official-interface variants and reuse independent safety checks without editing history."""
import argparse
import hashlib
import json
import re
import subprocess
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
LOCAL = HERE.parent / 'local'
SOURCES = {'v11': ROOT/'algorithms/11_objective/11.cpp',
           'v13': ROOT/'algorithms/13_prices/13.cpp',
           'v14': HERE.parent/'14.cpp'}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def compile_cpp(source, output, extra=()):
    subprocess.run(['g++', '-std=c++17', '-O2', '-Wall', '-Wextra',
                    '-I'+str(ROOT/'contestant_v1_2_r1/include'), str(source),
                    *map(str, extra), '-o', str(output)], check=True, cwd=ROOT)


def inject_core(adapter, core):
    text, count = re.subn(r'#include "../../algorithms/[^\"]+"',
                          lambda _: '#include "'+core.as_posix()+'"', adapter)
    if count != 1:
        raise ValueError('expected exactly one solver include in official adapter')
    return text


def build():
    LOCAL.mkdir(parents=True, exist_ok=True)
    adapter = (ROOT/'contestant_v1_2_r1/src/strategy.cpp').read_text(encoding='utf-8')
    metadata = {}
    for label, core in SOURCES.items():
        strategy = LOCAL/(label+'_strategy.cpp')
        strategy.write_text(inject_core(adapter, core), encoding='utf-8')
        exe = LOCAL/(label+'.exe')
        compile_cpp(ROOT/'contestant_v1_2_r1/src/main.cpp', exe, [strategy])
        metadata[label] = {'source_sha256': sha(core), 'binary_sha256': sha(exe)}
        print('built '+label, flush=True)
    (LOCAL/'build.json').write_text(json.dumps(metadata, indent=2)+'\n', encoding='utf-8')


def checks():
    tests = ['profit_neighborhood', 'core_bounds_cache', 'residue_bounds',
             'narrow_residue', 'incumbent_search', 'extra_schedule',
             'fallback_interface', 'contestant_api', 'pair_exchange', 'incumbent_exchange']
    rows = []
    for name in ['mixture', 'price_refine'] + tests + ['objective_contract']:
        if name in ('objective_contract', 'price_refine', 'mixture'):
            source = HERE/(name+'.cpp')
        else:
            original = ROOT/'algorithms/10_profit/tests'/(name+'.cpp')
            text = original.read_text(encoding='utf-8').replace('../10.cpp', SOURCES['v14'].as_posix())
            text = text.replace('../../../contestant_v1_2_r1/src/strategy.cpp',
                                (LOCAL/'v14_strategy.cpp').as_posix())
            source = LOCAL/(name+'.cpp')
            source.write_text(text, encoding='utf-8')
        exe = LOCAL/(name+'.exe')
        compile_cpp(source, exe, [LOCAL/'v14_strategy.cpp'] if name == 'contestant_api' else [])
        start = time.perf_counter()
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=180)
        row = {'test': name, 'passed': run.returncode == 0,
               'seconds': time.perf_counter()-start, 'output': run.stdout+run.stderr}
        rows.append(row)
        report = {'source_sha256': sha(SOURCES['v14']), 'checks': rows}
        (HERE.parent/'results/14_checks.json').write_text(
            json.dumps(report, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
        print(name+': '+('PASS' if row['passed'] else 'FAIL'), flush=True)
        if not row['passed']:
            raise RuntimeError(row['output'])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--checks', action='store_true')
    parser.add_argument('--skip-build', action='store_true')
    args = parser.parse_args()
    if not args.skip_build:
        build()
    if args.checks:
        checks()
