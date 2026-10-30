"""编译并运行独立正确性测试，不读取官方测试集。产物留在忽略的 local/。"""
from pathlib import Path
import json
import subprocess
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
OUTPUT = HERE.parent / 'local' / 'checks'
OUTPUT.mkdir(parents=True, exist_ok=True)
tests = [
    'objective_search', 'profit_neighborhood', 'core_bounds_cache',
    'residue_bounds', 'narrow_residue', 'incumbent_search',
    'extra_schedule', 'fallback_interface', 'contestant_api',
    'pair_exchange', 'incumbent_exchange',
]
rows = []
for name in tests:
    executable = OUTPUT / (name + ('.exe' if __import__('os').name == 'nt' else ''))
    command = ['g++', '-std=c++17', '-O2', '-I'+str(ROOT/'contestant_v1_2_r1/include'),
               str(HERE/(name+'.cpp'))]
    if name == 'contestant_api':
        command.append(str(ROOT/'contestant_v1_2_r1/src/strategy.cpp'))
    command += ['-o', str(executable)]
    subprocess.run(command, cwd=ROOT, check=True)
    start = time.perf_counter()
    run = subprocess.run([str(executable)], cwd=ROOT, capture_output=True,
                         text=True, timeout=180)
    row = dict(test=name, passed=run.returncode == 0,
               seconds=round(time.perf_counter()-start, 3),
               output=run.stdout+run.stderr)
    rows.append(row)
    (OUTPUT/'results.json').write_text(json.dumps(rows, ensure_ascii=False, indent=2)+'\n',
                                      encoding='utf-8')
    print(name + ': ' + ('PASS' if row['passed'] else 'FAIL'), flush=True)
    if not row['passed']:
        raise RuntimeError(row['output'])
print(f'{len(rows)} suites passed; results: {OUTPUT / "results.json"}')
