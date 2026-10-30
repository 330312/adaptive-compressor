# 数据生成与复现

本目录只保留生成、复现和输入输出校验。算法评测工具位于 [当前版本 tests](../algorithms/10_profit/tests/)。

| 文件 | 用途 |
| --- | --- |
| `simple.cpp` | 队友最初的小型随机生成器，作为构造参考 |
| `synthetic.cpp` | 可设种子、规模、阶段与预算的通用生成器 |
| `adversarial.mjs` | 构造整数资源取舍、紧预算及扰动反例 |
| `cases.json` | 已有数据的生成参数与 SHA256 |
| `reproduce.mjs` | 根据参数复现指定数据并校验摘要与见证 |
| `check.mjs` | 早期输入格式的流式 BigInt 校验器 |

在仓库根目录运行：

```powershell
New-Item -ItemType Directory -Force generators/bin
New-Item -ItemType Directory -Force data/local

g++ -std=c++17 -O2 generators/synthetic.cpp -o generators/bin/synthetic.exe
./generators/bin/synthetic.exe --group C --n 1000 --seed 2 --out data/local/test.in
node generators/check.mjs data/local/test.in

node generators/reproduce.mjs adversarial/small9_perturbed.in
```

通用生成器参数包括 `--group A..F`、`--n`、`--options`、`--seed`、`--mode`、`--slack-ppm`、`--out`。模式包括 `independent`（宽松）、`capacity`（容量）、`coupled`（双预算）、`stages`（两阶段）、`balanced`（精确平衡）、`ties`（决胜）、`boundary`（数值边界）、`extreme` 与 `extreme-hard`（极端资源取舍）。

生成 `name.in` 时附带 `name.in.witness.out` 和 `name.in.meta.json`。见证仅证明可行，不一定最优。`reproduce.mjs` 可指定一个文件或整个数据族；不带参数只显示用法。某些大规模数据族会占用较多磁盘，建议按文件复现。同名输出会覆盖。

`check.mjs` 用于早期格式；正式发布包格式需用发布包的 `tools/checker.py`。两种格式不能直接混用。

独立生成对照使用 `algorithms/10_profit/tests/compare.py`；按已有数据族批量运行使用 `algorithms/10_profit/tests/benchmark.mjs`；公开评测复现工具为同目录 `public_benchmark.py`。本地生成数据与运行产物不纳入 Git。
