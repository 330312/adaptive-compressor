# 数据生成

- `gen_simple.cpp`：队友的小生成器，固定规模、时间种子，输出输入数据。
- `gen_strong.cpp`：固定种子、多规模、多阶段和紧预算，输出输入、可行见证及元数据。
- `adversarial.mjs`：小型对抗数据；`--family generalization` 生成另一组紧预算数据。
- `cases.json`：122 份历史输入的精简生成参数及 SHA256。
- `reproduce.mjs`：按参数恢复指定输入，校验见证并核对 SHA256。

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
```

不带参数只列出用法，不会直接生成大数据。`extreme20` 整组约 1.5 GB，按需生成；输出写入忽略的 `generated/`，同名文件会覆盖。Linux 将 C++ 生成器命名为 `gen`。
