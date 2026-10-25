# 自适应压缩策略优化

每个算法一个 C++ 文件，说明与源码放在一起。

```text
algorithms/   四个算法版本及各自的 Markdown 说明
generators/   简易生成器、强生成器、对抗数据与复现参数
data/         普通样例、紧预算、二选一及未解反例，共四组
check.mjs     独立整数校验器
```

| 版本 | 源码 | 说明 |
| --- | --- | --- |
| 价格 + 贪心修复 | [baseline.cpp](algorithms/baseline.cpp) | [说明](algorithms/baseline.md) |
| 小范围 DP | [baseline_dp.cpp](algorithms/baseline_dp.cpp) | [说明](algorithms/baseline_dp.md) |
| 分阶段近似 DP | [baseline_beam.cpp](algorithms/baseline_beam.cpp) | [说明](algorithms/baseline_beam.md) |
| 通用折半搜索 + 大范围重选，当前主版本 | [baseline_hybrid.cpp](algorithms/baseline_hybrid.cpp) | [说明](algorithms/baseline_hybrid.md) |

需要 GCC C++17（支持 `__int128`）和 Node.js，无 npm 依赖。Windows 在仓库根目录运行：

```powershell
g++ -std=c++17 -O2 algorithms/baseline_hybrid.cpp -o solver.exe
cmd /c "solver.exe < data/sample.in > answer.out"
node check.mjs data/sample.in answer.out
```

Linux 可将程序命名为 `solver`，使用 `./solver < data/sample.in > answer.out`。

生成数据见 [generators/README.md](generators/README.md)。完整历史数据不常驻工作区，122 份输入的参数和 SHA256 合并在一个 `cases.json` 中，按需生成即可。输出目录 `generated/` 和编译产物均不提交 Git。

`data/*.witness.out` 是可行见证，不保证最优。`data/unresolved.in` 保留当前仍会失败的反例；算法大规模部分是启发式，仍可能找不到可行解，也尚未保证 2 秒时限。
