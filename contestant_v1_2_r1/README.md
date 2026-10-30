# 自适应压缩策略优化：参赛选手材料 v1.2-r1

当前算法为数字版本 **14（冻结，按请求直接上传待评测）**，源码放在 [algorithms/14_mixture/14.cpp](../algorithms/14_mixture/14.cpp)，接口直接引用，提交单文件同步生成。第 1～13 版保留；本版验证与未完成事项见 [第 14 版测试](../algorithms/14_mixture/14_test.md)。

本包可向参赛者提供。数据为抽象算法A/B/C的合成参数，不需要真实压缩或原始业务数据。输入协议兼容带FallbackOptionId的v1.1。本次只整理和补齐发布材料，不改变已有输入、目标或优化权重。

第 13 版在第 11 版上增加资源价格阈值搜索；cohort 的初步 8 组检查均达到附带目标。本版结果另见第 13 版测试记录。以下为第 11 版的历史记录：第 11 版从第 9 版出发，选择性迁入成本导向思路，保留原精修调度。独立验收按每例三轮中位数对比第 9 版为 10 改善、7 相同、0 退步；这不是官方得分。以下历史验收记录仅对应其原始版本；第 10 版合并说明仍见 [第 10 版说明](../algorithms/10_profit/10_merge.md)。

## 仓库中的 hybrid 接口适配

`src/strategy.cpp` 已实现官方 `OptimizeCompressionStrategy` 接口，调用仓库中的 `../algorithms/14_mixture/14.cpp`。每次调用独立创建求解器，将逐阶段候选汇总后进行搜索，返回与输入顺序一致的真实对象编号、方案编号和两项资源总量。权重、总代价和搜索中的资源统计使用 128 位整数。

当前单文件已同步共用算法，并加入多方向上界剪枝、重复缩核及多对象分支搜索；验证见 [改进说明](https://github.com/330312/adaptive-compressor/blob/b80a0d5f3f2146a4f8529f737dc00bcb2601020e/versions/1/reports/INCUMBENT_IMPROVEMENT.md)。此前 `f62daaf` 引入的双点交换采用离线扫描与树状数组，复杂度为 `O(K log K)`，其中 `K` 为可替换方案数。保底处理与官方函数签名保持一致。生成文件开头记录算法源码的 SHA256（UTF-8、LF），用于核对其是否与共用源码同步。

以下为远端版本 e83924c 的方法与历史验收记录，合并后的结果另见新版报告：

在此基础上增加了可行解上的多对象微调：先尝试一至两个降代价目标，再贪心找其他对象腾出资源，只接受整组可行且净代价下降的替换。它复用评分池并使用局部搜索剩余预算，最多 60ms。独立新种子验收为 17/17 可行，9 例代价下降、8 例相同；本轮未使用官方测试调参，详见仓库算法说明末尾。

双点收尾支持最多四轮连续改进，只有上一轮完整扫描且降代价、剩余时间充足时才继续，共用既有截止。独立新种子对照中 17/17 可行，8 例改善、8 例相同、1 例增加约 0.000088%；没有引入额外版本中隐藏 fallback 上界的做法。

版本 `50323df` 的单文件在官方检查器设置每文件 2 秒超时后，公开测试通过 52/52，公开优化分为 12.7917/15；另通过 10000 组双点枚举对照和 150 组小规模接口枚举对拍。这是增加多对象微调之前的记录，不是新版本重新取得的分数，也不代表隐藏集表现。


先保存所有对象的 fallback 组合。支配删除和资源下界预处理后，将保底候选映射到当前候选；若它被支配删除，则选资源不更多、完整目标不更差的替代者，以此初始化可行解。随后执行价格选择、大范围重选和局部改进。搜索未得到更好的结果时保留保底答案，输入的保底保证仍然有效。

在本目录编译和生成单文件：

```bash
g++ -std=c++17 -O2 -Wall -Wextra -Iinclude src/main.cpp src/strategy.cpp -o solution
python3 tools/make_submission.py
g++ -std=c++17 -O2 submission.cpp -o submission
```

`submission.cpp` 已展开共用算法，可独立提交；修改算法或接口后需重新生成。模块化编译需要保留本目录与仓库 `algorithms/` 的相对位置。每次函数调用的搜索软预算为 1600 毫秒，包含候选转换；主程序使用按块快读，剩余时间留给读写、分配和清理开销。多用例会分别计时，软预算不能保证任意机器上整程序严格不超过 2 秒。

独立运行 `algorithms/10_profit/10.cpp` 时，加 `--fallback-input` 读取发布包格式；不加此参数仍读取仓库已有的七字段对象行。两种格式不能直接混读。

先读docs/01_PROBLEM_zh.md（完整题面），国际参赛者可读docs/01_PROBLEM_en.md与docs/05_QUICKSTART_en.md；格式重点见docs/02_FORMAT_AND_FALLBACK.md，代码使用见docs/03_STARTER_AND_SUBMISSION.md。

```bash
make
./bin/solution < samples/sample.in > candidate.out
python3 tools/checker.py samples/sample.in candidate.out
python3 tools/check_suite.py ./bin/baseline --suite optimization --report report.json
```

内容：完整中英文题面；36个基础公开练习与16个优化公开测试；示例输出与公开目标；C++17数据结构、读写框架、fallback起点、指标函数；基础改进算法；单例checker和公开批量检查工具；单文件提交生成器；方案说明模板。

优化集公开部分满分15，隐藏部分35，总优化分50。36个练习不叠加优化权重。剩余评分细则、正式机器、编译命令和资源上限以主办方赛前公告为准；本地检查不等于完整正式评测。

最终公开公告应明确哪种语言的题面具有解释优先级。此包不含隐藏输入、隐藏答案、生成种子、强参考算法、最优性证明或内部标定报告。SHA256SUMS可用于文件完整性校验。

最新单文件已同步整数余数剪枝与按资源缺口选组，详见 [新版报告](https://github.com/330312/adaptive-compressor/blob/b80a0d5f3f2146a4f8529f737dc00bcb2601020e/versions/7/reports/RESIDUE_IMPROVEMENT.md)。旧版及其报告保存在 [历史快照](../algorithms/1_exchange/)。公开三轮得分为 14.923646、14.915942、14.914349 / 15；这不是隐藏集得分保证，个别用例实际代价仍有退步。

最终已合并远端有界交换方法并重新验证，见 [最终合并版报告](https://github.com/330312/adaptive-compressor/blob/b80a0d5f3f2146a4f8529f737dc00bcb2601020e/versions/7/reports/RESIDUE_MERGED_TEST_REPORT.md)。公开三轮为 14.917074、14.929512、14.917074 / 15；52 个独立用例全部通过，共 84 次运行无超时。合并前记录及旧版均保留。

第二次合并远端重复双点交换后的[最终上传版报告](https://github.com/330312/adaptive-compressor/blob/b80a0d5f3f2146a4f8529f737dc00bcb2601020e/versions/6/reports/RESIDUE_FINAL_TEST_REPORT.md)：52/52 公开用例通过，本轮 14.927128 / 15，X 组四例达到目标。前文三轮分数属于之前合并版；各版源码和报告均保留。
