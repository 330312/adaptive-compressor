#!/usr/bin/env python3
"""将官方接口、共用 hybrid 算法及主程序合并为可独立提交的单文件。"""
from pathlib import Path
from hashlib import sha256
root = Path(__file__).resolve().parents[1]
core = (root.parent/'algorithms/baseline_hybrid.cpp').read_text(encoding='utf-8')
# 记录规范化为 LF 后的算法源码摘要，便于确认单文件是否同步了算法改动。
parts = ['// 自动生成：请修改算法或接口源码后运行 tools/make_submission.py。\n'
         '// hybrid SHA256 (UTF-8, LF): '+sha256(core.encode('utf-8')).hexdigest()]
for name in ('include/strategy.hpp', 'include/metrics.hpp', 'src/strategy.cpp', 'src/main.cpp'):
    lines = (root/name).read_text(encoding='utf-8').splitlines()
    if name == 'src/strategy.cpp':
        # 展开共用源码，提交时不依赖发布包外的 algorithms 目录。
        lines = '\n'.join(lines).replace(
            '#include "../../algorithms/baseline_hybrid.cpp"', core).splitlines()
    parts.append('// ---- '+name+' ----\n'+'\n'.join(
        line for line in lines if line.strip() not in
        ('#pragma once', '#include "strategy.hpp"', '#include "metrics.hpp"')))
(root/'submission.cpp').write_text('\n\n'.join(parts)+'\n', encoding='utf-8')
print('submission.cpp')
