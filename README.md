# 自适应压缩策略优化

每个算法一个 C++ 文件，说明与源码放在一起。

参赛选手发布包见 [contestant_v1_2_r1](contestant_v1_2_r1/README.md)，包含题面、提交模板、校验工具和公开测试数据。

当前 hybrid 已适配发布包的 `OptimizeCompressionStrategy` 接口，可按发布包 README 编译，或直接提交生成的 [submission.cpp](contestant_v1_2_r1/submission.cpp)。独立 hybrid 程序读取发布包数据时需加 `--fallback-input`，读取仓库历史数据时不加。

完整的算法、实现与仓库报告见 [REPORT.md](REPORT.md)；主版本的详细推导和实验记录见 [算法说明](algorithms/baseline_hybrid.md)。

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

生成数据见 [generators/README.md](generators/README.md)。352 份输入的参数和 SHA256 合并在一个 `cases.json` 中，按需生成即可。输出目录 `generated/` 和编译产物均不提交 Git。

主版本默认从每例读入前计时，搜索软截止为 1800 毫秒，给输出等留余量。价格选择、近似修复、整数下界和安全缩核之后，默认增加全量双点收尾、简单整数方向与阶段调度。低密度哈希和较小候选集已实现并比较，保留为实验开关，未默认开启。

相对提交 `0ec362a`，三批共 72 份新种子的可行数由 **55/72 提升到 61/72**，没有丢掉基准成功的数据；共同成功的 55 份中，8 份代价降低、46 份相同、1 份仅有极小增加。本轮默认程序均在 2 秒外部超时内结束，最长约 1.92 秒。历史 167 份回归为 165/167、无超时。完整比较、退步记录和参数冻结方式见 [算法说明](algorithms/baseline_hybrid.md)。

`data/*.witness.out` 是可行见证，不保证最优。`data/sparse.in` 和 `data/many.in` 分别是已能解决的 48 对象、20 对象反例；`data/unresolved.in` 保留历史名称，对应的 18 对象反例现已可解。仍有低密度、多候选紧预算样例未解决，部分实例在时间边界附近波动。启发式部分仍可能找不到可行解，软预算也不构成任意机器上严格 2 秒的保证。

运行固定对抗集并独立检查答案：

```powershell
node generators/stress.mjs ./solver.exe
node generators/stress.mjs ./solver.exe --family validation
node generators/stress.mjs ./solver.exe --family controls
node generators/stress.mjs ./solver.exe --family performance
node generators/stress.mjs ./solver.exe --family candidate-validation
node generators/stress.mjs ./solver.exe --family final-validation
```

脚本默认设置 2000 毫秒外部超时，`--limit-ms 0` 可取消。本轮历史 `stress` 集为 `18/18`，`validation` 为 `52/52`，`controls` 为 `8/10`；仍有低密度反例，时间边界也有波动。含失败的数据族返回非零退出码，结果写入对应数据族的 `results.json`。

`--no-pair`、`--no-simple-cuts`、`--no-schedule` 分别关闭默认三项新增方法。`--low-hash`、`--small-shortlist` 开启实验功能；`--search-ms 0` 取消整例搜索截止，适合离线分析。不能把全部开启视为最优配置，未知数据上的收益仍需独立验证。

模搜索根据整数下界证明的资源区间触发，覆盖精确平衡、扰动、余量、比例变化及固定对象等情况。普通数据继续使用价格与近似搜索，详见算法说明中的泛化测试。


双点收尾现使用离线扫描和树状数组，复杂度为 `O(K log K)`，不再受 6000 个替换上限限制。新增随机枚举对照测试及万级对象基准，见 [算法说明](algorithms/baseline_hybrid.md#离线双点查询验证)。历史报告中的平方复杂度及规模上限描述对应修改前版本。

此前版本的官方接口与提交程序测试见 [测试报告](reports/LATEST_TEST_REPORT.md)：52 个公开用例均通过，优化集三轮得分为 12.823640、12.823569、12.805526 / 15；附逐次原始记录与复现脚本。

基于已知可行解的改进：保留多组价格进行安全缩核，改进上界后重复缩核，并加入最多 64 个对象的限节点联合分支搜索。独立随机枚举验证及复现方式见 [改进说明](reports/INCUMBENT_IMPROVEMENT.md)。

余数剪枝前版本的[测试报告](reports/INCUMBENT_TEST_REPORT.md)：52 个公开用例全部通过，三轮优化得分为 12.829850、12.829833、12.815671 / 15；共 84 次运行无超时，附独立随机对照及原始记录。测试期间未查看样例内容或调参。

新版加入精确资源总量下的整数余数剪枝，以及按资源缺口组装核心。[改进与回归报告](reports/RESIDUE_IMPROVEMENT.md)：X 组四例均达到公开目标，公开三轮为 14.923646、14.915942、14.914349 / 15；旧版源码和报告保存在 [versions/v13d2edd](versions/v13d2edd/)。

远端版本 e83924c 的历史方法与验收记录：

已有可行解后，新增多对象微调：锁定收益替换，再贪心腾出空间与时间，整组可行且净代价下降才接受。复用评分池和剩余局部预算，不延长整例截止。开发对照 15 例中 6 例改善，冻结后的独立验收 17 例中 9 例改善，均无新增失败或代价退步；本轮未使用官方测试调参，详见算法说明末尾。


最终已合并远端有界交换方法并重新验证，见 [最终合并版报告](reports/RESIDUE_MERGED_TEST_REPORT.md)。公开三轮为 14.917074、14.929512、14.917074 / 15；52 个独立用例全部通过，共 84 次运行无超时。合并前记录及旧版均保留。

第二次合并远端重复双点交换后的[最终上传版报告](reports/RESIDUE_FINAL_TEST_REPORT.md)：52/52 公开用例通过，本轮 14.927128 / 15，X 组四例达到目标。前文三轮分数属于之前合并版；各版源码和报告均保留。
