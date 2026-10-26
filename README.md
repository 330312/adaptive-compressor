# 自适应压缩策略优化

每个算法一个 C++ 文件，说明与源码放在一起。

```text
algorithms/   四个算法版本及各自的 Markdown 说明
generators/   简易生成器、强生成器、对抗数据与复现参数
data/         样例、紧预算、二选一、多候选及未解反例，共六组
check.mjs     独立整数校验器
```

| 版本 | 源码 | 说明 |
| --- | --- | --- |
| 价格 + 贪心修复 | [baseline.cpp](algorithms/baseline.cpp) | [说明](algorithms/baseline.md) |
| 小范围 DP | [baseline_dp.cpp](algorithms/baseline_dp.cpp) | [说明](algorithms/baseline_dp.md) |
| 分阶段近似 DP | [baseline_beam.cpp](algorithms/baseline_beam.cpp) | [说明](algorithms/baseline_beam.md) |
| 资源下界 + 模筛选 + 大范围重选，当前主版本 | [baseline_hybrid.cpp](algorithms/baseline_hybrid.cpp) | [说明](algorithms/baseline_hybrid.md) |

需要 GCC C++17（支持 `__int128`）和 Node.js，无 npm 依赖。Windows 在仓库根目录运行：

```powershell
g++ -std=c++17 -O2 algorithms/baseline_hybrid.cpp -o solver.exe
cmd /c "solver.exe < data/sample.in > answer.out"
node check.mjs data/sample.in answer.out
```

Linux 可将程序命名为 `solver`，使用 `./solver < data/sample.in > answer.out`。

生成数据见 [generators/README.md](generators/README.md)。260 份输入的参数和 SHA256 合并在一个 `cases.json` 中，按需生成即可。输出目录 `generated/` 和编译产物均不提交 Git。

主版本默认从每例读入前计时，搜索软截止为 1800 毫秒，给输出等留余量。取得可行解后统一进行联合改进，扩展流式试探用于补充可行性搜索。154 组回归的可行数由 151 提升至 152，另 5 组十万对象数据均通过。包含 8 组验证种子的完整 167 份输入中，41 组代价降低、121 组相同、1 组略高，新增解出 1 组；本轮均在 2 秒内结束。详见算法说明中的实测与适用边界。

`data/*.witness.out` 是可行见证，不保证最优。`data/sparse.in` 和 `data/many.in` 分别是已能解决的 48 对象、20 对象反例；`data/unresolved.in` 保留历史名称，对应的 18 对象反例现已可解。仍有三个生成参数中的紧预算样例未解决。启发式部分仍可能找不到可行解，软预算也不构成任意机器上严格 2 秒的保证。

运行固定对抗集并独立检查答案：

```powershell
node generators/stress.mjs ./solver.exe
node generators/stress.mjs ./solver.exe --family validation
node generators/stress.mjs ./solver.exe --family controls
node generators/stress.mjs ./solver.exe --family performance
```

脚本默认设置 2000 毫秒外部超时，`--limit-ms 0` 可取消。固定 `stress` 集为 `18/18`；不同种子的 `validation` 集为 `52/52`；`controls` 为 `8/10`，包含未解反例，会返回非零退出码。详细结果写入对应数据族的 `results.json`。求解器的 `--search-ms 0` 可取消整例搜索截止，适合离线分析。

模搜索根据整数下界证明的资源区间触发，覆盖精确平衡、扰动、余量、比例变化及固定对象等情况。普通数据继续使用价格与近似搜索，详见算法说明中的泛化测试。
