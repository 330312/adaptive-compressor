# 数据生成

- `gen_simple.cpp`：队友的小生成器，固定规模、时间种子，输出输入数据。
- `gen_strong.cpp`：固定种子、多规模、多阶段和紧预算，输出输入、可行见证及元数据。
- `adversarial.mjs`：小型对抗数据；`--family generalization` 生成另一组紧预算数据。
- `cases.json`：272 份输入的精简生成参数及 SHA256。
- `reproduce.mjs`：按参数恢复指定输入，校验见证并核对 SHA256。
- `stress.mjs`：按数据族运行并校验，可同时比较两个可执行程序，默认运行 18 份固定对抗数据。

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

对抗数据的参数可以组合使用，见证只用于校验，不会传给求解器：

| 参数 | 用途 |
| --- | --- |
| bits | 数值跨度 |
| ratio: [a,b]、slope | 压缩时间与节省空间的比例，ratio 支持整数除法产生的舍入 |
| jitter、slack | 时间扰动与预算余量 |
| overhead | 部分候选额外增加压缩时间，检查联合资源下界剪枝 |
| varySize、varyOptions | 不同对象大小、不同候选数 |
| permute | 随机对象顺序、候选顺序及编号 |
| costs、weights | 不同频率、优先级、解压时间、权重及恢复时延过滤 |
| independent | 时间与节省空间独立采样，作为普通数据对照 |
| fixed | 前若干对象只有一个候选，检查有效组合数与总 N 的区别 |
| resourceScale | 同时缩放空间、压缩时间和 Wr，保持可行性与目标排序等价 |

```powershell
node generators/stress.mjs ./solver.exe
node generators/stress.mjs ./solver.exe ./another_solver.exe
node generators/stress.mjs ./solver.exe --family literature
node generators/stress.mjs ./solver.exe --family validation
node generators/stress.mjs ./solver.exe --family controls
node generators/stress.mjs ./solver.exe --family validation --no-mod
```

脚本通过 `reproduce.mjs` 逐个恢复输入，校验见证及 SHA256，运行程序，再用 `check.mjs` 检查输出。结果写入 `generated/数据族/results.json`；没有找到解会单独记录，非法答案直接报错。默认对每次程序运行设置 **2000 毫秒外部超时**，包含进程启动和输出，生成与校验不计入。超时单独记录，并返回非零退出码。

`--limit-ms 0` 取消外部超时；`--limit-ms 4000` 可改为 4 秒。`--search-ms`、`--beam-ms`、`--no-mod`、`--no-regret`、`--no-price-cut`、`--no-shortlist` 只传给第一个程序；第二个程序使用默认参数。例如离线放宽预算：`node generators/stress.mjs ./solver.exe --search-ms 0 --limit-ms 0`。涉及 C++ 强生成器的数据族需要先编译根目录的 `gen.exe`。

| 数据族 | 数量 | 主要内容 |
| --- | --- | --- |
| stress | 18 | 固定对抗集，当前全部找到可行解 |
| literature | 32 | 文献思路开发集，窄区间、不同组合数及普通数据 |
| validation | 52 | 使用不同种子的验证集，当前全部找到可行解 |
| controls | 10 | 低密度、固定对象、宽余量、比例和等价数值缩放 |
| literature-strong | 13 | 强生成器的普通数据，最大十万对象 |
| performance | 5 | 十万对象、百万候选，含独立资源、紧预算、大整数和同代价情况 |
| time-validation | 8 | 算法确定后追加的新种子，48～50 对象、大整数、扰动和编号重排 |
| candidate-validation | 12 | 8 个多候选紧预算种子及 4 个资源比例变化种子，保留未解样例 |

`controls` 本轮为 `9/10`，其中 52 对象二选一的数据在复测中存在时间边界波动；16 对象十选一的数据仍失败。`controls/control-1.in` 对应保留历史名称的 `data/unresolved.in`，现已可解；已能解决的 `stress/wide-20-9305.in` 对应 `data/many.in`。失败数据继续保留，不跳过，也不将失败解释为无解。

`time-validation` 首轮为 `7/8`：候选分层试探解出了 `time-check-3.in`，`time-check-7.in` 因接近搜索截止而失败。之后在 2 秒外部超时下交错复测三次，前者为比较程序 0/3、本程序 3/3，后者均为 3/3。完整首轮结果没有用后续成功覆盖。

增加试探收尾余量后的最终严格复测为 `7/8`、无超时，但 `time-check-3` 在这次较慢的试探中未找到解。它仍有时限风险，不能视为稳定通过。

`candidate-validation` 为比较程序 0/12、本程序 3/12；前八份为 3/8，资源比例变化四份为 0/4。增加试探分支的收尾余量后，2 秒外部超时复测为 3 份成功、9 份未找到、0 份超时，最慢约 1.97 秒。可用 `node generators/stress.mjs ./solver.exe --family candidate-validation --no-shortlist` 关闭候选试探，检验这一类数据上的实际收益。结果和局限见 [算法说明](../algorithms/baseline_hybrid.md)。
