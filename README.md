# 自适应压缩策略优化

为每个对象选择一个压缩方案，在空间、总压缩时间和单对象恢复时延约束下最小化加权代价。正式题目与接口以 [contestant_v1_2_r1](contestant_v1_2_r1/) 为准。

## 当前版本：9

- 算法源码：[algorithms/9.cpp](algorithms/9.cpp)。
- 兼容入口：[baseline_hybrid.cpp](algorithms/baseline_hybrid.cpp)，与 9.cpp 内容一致。
- 官方单文件：[submission.cpp](contestant_v1_2_r1/submission.cpp)，由共用算法及接口生成。
- 改进说明：[algorithms/9.md](algorithms/9.md)。版本及摘要：[VERSION.json](algorithms/VERSION.json)。

第 9 版保留基础搜索，并让未证明最优的用例继续使用剩余预算：轮换核心、逐步提高节点预算，同时保留输入输出余量。

## 数字版本与历史

旧版保存到 [versions/1](versions/1/)～[versions/8](versions/8/)，仅保留可独立编译的算法、提交单文件和对应报告。第 8 版是本轮改进前的版本。旧目录到数字目录的映射见 [版本索引](versions/README.md)。以后修改算法前先归档当前版本，再递增数字编号。

冻结归档的内容与原报告保持不变，其中旧目录链接可通过索引中的映射查找。Git 来源提交及规范化 SHA256 保存在各版 reports/ARCHIVE.json。

## 编译和接口

需要支持 128 位整数的 GNU C++17。

~~~powershell
g++ -std=c++17 -O2 -Wall -Wextra algorithms/9.cpp -o solver.exe
g++ -std=c++17 -O2 -Wall -Wextra contestant_v1_2_r1/submission.cpp -o submission.exe
~~~

独立算法入口使用 --fallback-input 读取正式发布包的 fallback 格式；不加该参数读取仓库原有格式。官方 submission.exe 不需要此参数。完整输入协议见 [正式题面](contestant_v1_2_r1/docs/01_PROBLEM_zh.md) 与 [格式说明](contestant_v1_2_r1/docs/02_FORMAT_AND_FALLBACK.md)。修改算法后用 tools/make_submission.py 重新生成提交单文件。

## 验证与报告

本轮独立随机对照和公开回归见 [第 9 版报告](reports/VERSION_9_REPORT.md)。前一版本复测见 [旧版报告](reports/RETEST_E51AA9B_REPORT.md)；历史报告与原始 JSON 继续保留在 reports 及各版快照中。

独立验证位于 tests，生成与回归工具位于 generators。tests/core_bounds_cache.cpp 检查多方向下界、缓存复用及失效、完整决胜和中断边界。算法设计与参数选择不依赖公开用例编号或答案。

其他算法思路保留在 algorithms/baseline.cpp、baseline_dp.cpp、baseline_beam.cpp 及各自说明中，不与当前数字版本号混用。

每个历史版本仅保留 code/algorithm.cpp、code/submission.cpp 与 reports/。测试、生成器和辅助工具统一保留在主仓库，不在每版重复归档。
