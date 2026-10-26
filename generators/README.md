# 数据生成

- `gen_simple.cpp`：队友的小生成器，固定规模、时间种子，输出输入数据。
- `gen_strong.cpp`：固定种子、多规模、多阶段和紧预算，输出输入、可行见证及元数据。
- `adversarial.mjs`：小型对抗数据；`--family generalization` 生成另一组紧预算数据。
- `cases.json`：140 份输入的精简生成参数及 SHA256。
- `reproduce.mjs`：按参数恢复指定输入，校验见证并核对 SHA256。
- `stress.mjs`：运行 18 份固定对抗数据，可同时比较两个可执行程序。

在仓库根目录运行：

```powershell
g++ -std=c++17 -O2 generators/gen_strong.cpp -o gen.exe
./gen.exe --group C --n 1000 --seed 2 --out generated/test.in
node check.mjs generated/test.in
```

常用参数：`--group A..F`、`--n`、`--options`、`--seed`、`--mode`、`--slack-ppm`、`--out`。

| mode | 主要内容 |
| --- | --- |
| independent | 预算宽松 |
| capacity | 仅空间紧张 |
| coupled | 双预算取舍 |
| stages | 两阶段取舍 |
| balanced / ties / boundary | 精确资源平衡、决胜或大整数边界 |
| extreme / extreme-hard | 极端方案、随机中档和紧预算 |

指定 `--out name.in` 后，还会生成 `name.in.witness.out` 和 `name.in.meta.json`。见证证明有解，不保证最优；求解器只读取 `.in`。

复现单份输入，或按数据族生成整组：

```powershell
node generators/reproduce.mjs suite/A-2.in
node generators/reproduce.mjs adversarial
node generators/reproduce.mjs generalization/random-48-2-5011.in
node generators/reproduce.mjs stress
```

不带参数只列出用法，不会直接生成大数据。`extreme20` 整组约 1.5 GB，按需生成；输出写入忽略的 `generated/`，同名文件会覆盖。Linux 将 C++ 生成器命名为 `gen`。

对抗数据的 `bits` 控制数值跨度；`overhead` 为部分候选增加压缩时间，使预算极紧时混入大量必然不可行的选择。与 `jitter`、`slack`、`slope` 等参数组合，可以分别检查数值精度、资源下界剪枝、余量和不同资源量纲。见证只用于校验，不会传给求解器。

```powershell
node generators/stress.mjs ./solver.exe
node generators/stress.mjs ./solver.exe ./another_solver.exe
```

脚本逐个生成输入，校验见证及 SHA256，运行程序，再用 `check.mjs` 检查输出。结果写入 `generated/stress/results.json`；没有找到解会单独记录，非法答案则直接报错。单次运行有 60 秒保护上限。

固定对抗集包含数值跨度很大的二选一、多候选、额外时间开销、资源比例差异和预算扰动。目前 `stress/wide-20-9305.in` 仍未找到可行解，对应 `data/unresolved.in`；脚本保留它并返回非零退出码，不跳过失败。
