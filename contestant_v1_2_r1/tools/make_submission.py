#!/usr/bin/env python3
"""Bundle the modular C++ starter into a single submission.cpp."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
parts = []
for name in ('include/strategy.hpp', 'include/metrics.hpp', 'src/strategy.cpp', 'src/main.cpp'):
    lines = (root/name).read_text().splitlines()
    parts.append('// ---- '+name+' ----\n'+'\n'.join(
        line for line in lines if line.strip() not in
        ('#pragma once', '#include "strategy.hpp"', '#include "metrics.hpp"')))
(root/'submission.cpp').write_text('\n\n'.join(parts)+'\n')
print('submission.cpp')
