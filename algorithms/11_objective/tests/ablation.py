"""Build cumulative transfers from frozen v9 for development-only diagnosis."""
import hashlib
import json
import re
import subprocess
import sys
import argparse
from pathlib import Path
from harness import ROOT, LOCAL, SOURCES, compile_cpp, inject_core


def method(source, name):
    match = re.search(r'^    (?:bool|void|ld|Pools|vector<int>) '+name+r'\(', source, re.M)
    if not match:
        raise ValueError(name)
    end = source.index('\n    }', match.start())+len('\n    }')
    return source[match.start():end]


def build_ablations(focused=False):
    base = SOURCES['v9'].read_text(encoding='utf-8')
    # Use the preserved donor so rejected transfers remain reproducible after v11 is revised.
    candidate = SOURCES['v10'].read_text(encoding='utf-8')
    final = SOURCES['v11'].read_text(encoding='utf-8')
    adapter = (ROOT/'contestant_v1_2_r1/src/strategy.cpp').read_text(encoding='utf-8')
    variants = [('repair', True, False), ('groups', True, True), ('pools', False, True)]
    if focused:
        variants = [('repair_moves', False, True), ('starts', False, False)]
    for name, repair, pools in variants:
        source = base
        names = (['save', 'repair', 'solveBase'] if repair else [])
        if pools:
            names += ['buildPools', 'selectGroup', 'largeSearch', 'improveIncumbent']
        if name == 'repair_moves':
            names += ['repair']
        if name == 'starts':
            names += ['save']
        for function in names:
            donor = final if function == 'improveIncumbent' else candidate
            source = source.replace(method(source, function), method(donor, function), 1)
        if repair:
            source = source.replace('    // mode：0 为价格选择，', method(candidate, 'proposalCost')+'\n\n    // mode：0 为价格选择，', 1)
            source = source.replace('    // 对已有可行组合做最多两遍单点改进，', method(candidate, 'repairCost')+'\n\n    // 对已有可行组合做最多两遍单点改进，', 1)
        if name == 'repair_moves':
            source = source.replace('    // 对已有可行组合做最多两遍单点改进，', method(candidate, 'repairCost')+'\n\n    // 对已有可行组合做最多两遍单点改进，', 1)
        if name == 'starts':
            source = source.replace('    // mode：0 为价格选择，', method(candidate, 'proposalCost')+'\n\n    // mode：0 为价格选择，', 1)
        core = LOCAL/(name+'.cpp')
        core.write_text(source, encoding='utf-8', newline='\n')
        strategy = LOCAL/(name+'_strategy.cpp')
        strategy.write_text(inject_core(adapter, core), encoding='utf-8')
        compile_cpp(ROOT/'contestant_v1_2_r1/src/main.cpp', LOCAL/(name+'.exe'), [strategy])
        print('built ablation '+name, flush=True)


def compare(focused=False):
    sys.path.insert(0, str(ROOT/'contestant_v1_2_r1/tools'))
    from common import load_cases, parse_output, evaluate
    import time
    folder = ROOT/'data/local/objective_development_26301071'
    rows = []
    labels = ['v9', 'v11', 'repair', 'groups', 'pools']
    if focused:
        labels = ['v9', 'pools', 'repair_moves', 'starts']
    for n in ([512] if focused else [64, 512, 4096]):
        path = folder/f'integral_{n}.in'
        case, = load_cases(path)
        for repeat in range(3):
            shift = repeat%len(labels)
            for label in labels[shift:]+labels[:shift]:
                output = LOCAL/'ablation.out'
                start = time.perf_counter()
                with path.open('rb') as source, output.open('wb') as dest:
                    subprocess.run([str(LOCAL/(label+'.exe'))], stdin=source, stdout=dest, timeout=2, check=True)
                elapsed = time.perf_counter()-start
                parsed, = parse_output(output, [case])
                key = evaluate(case, parsed[1])
                rows.append(dict(n=n, repetition=repeat, variant=label, J=str(key[0]), seconds=elapsed))
            print(f'integral {n} repeat {repeat}: '+str([(x['variant'],x['J']) for x in rows[-len(labels):]]), flush=True)
    hashes = {label:hashlib.sha256((LOCAL/(label+'.exe')).read_bytes()).hexdigest() for label in labels}
    (LOCAL/('ablation_focus.json' if focused else 'ablation.json')).write_text(json.dumps(dict(binary_sha256=hashes, executions=rows),indent=2)+'\n',encoding='utf-8')


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--focused', action='store_true')
    args=parser.parse_args()
    build_ablations(args.focused)
    compare(args.focused)
