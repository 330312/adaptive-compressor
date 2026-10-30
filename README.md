# 自适应压缩策略优化

每个对象选择一个压缩方案，在空间、压缩时间及恢复时延约束下最小化加权总代价。正式题面和函数接口见 [发布包](contestant_v1_2_r1/README.md)。

```text
algorithms/                  算法、说明与测试结果
  1_exchange/
    1.cpp
    1_report.md
    1_test.md
    results/
  …
  13_prices/                 当前价格阈值搜索版
    13.cpp
    13_report.md
    13_test.md
    tests/                   独立验证与评测工具
    results/
contestant_v1_2_r1/           原发布包；仅同步源码路径与提交单文件
data/                       按来源和结构分组的数据
  README.md                  每份数据的规模、特性与输入格式
  sample/                    sample_1.in、sample_1.out
  cohort/                    解压后的多对象协同反例
  official/                  官方公开数据的完整副本
  local/                     本地生成数据，Git 忽略
generators/                 生成、复现与整数校验
README.md
```

## 工作区整理规范

| 位置 | 存放内容与命名 |
| --- | --- |
| `algorithms/<编号>_<简短单词>/` | 一版一个目录。单词描述主要改动，如 `7_bounds`、`9_schedule`，不统一命名为 hybrid。 |
| `<编号>.cpp` | 该版本可独立编译的算法源码，尽量保持单文件。 |
| `<编号>_report.md` | 算法思路、实现要点和适用边界。 |
| `<编号>_test.md` | 被测代码、验证方法、结果和未验证事项；没有测试记录就明确注明。 |
| `results/`、`tests/` | 前者放必要的测试汇总，后者放验证和评测工具，均归属对应算法版本。 |
| `data/<数据族>/` | 输入、答案及必要构造参数，如 `sample/sample_1.in`、`sample/sample_1.out`。每份数据的特性统一写入 `data/README.md`。 |
| `data/official/` | 官方公开数据副本，保留官方文件名、子目录和内容，纳入 Git；原件仍在发布包中。 |
| `generators/` | 仅放数据生成、复现、校验及其必要参数；算法评测工具放进算法版本的 `tests/`。 |
| `contestant_v1_2_r1/` | 保留发布包目录结构。需要同步算法时，只更新引用、构建依赖、相关说明及生成的提交单文件。 |

新算法沿用递增编号，说明、源码和测试记录放在一起；`0_greedy`、`0_dp`、`0_beam` 是并列的基础方案。不要把不同版本的代码和报告堆在 `algorithms/` 顶层，也不额外维护兼容源码副本。

数据输入用 `.in`，对应答案或见证用 `.out`。官方和已有反例保留原始文件名，不强制改名；新建普通数据族优先使用 `<数据族>_<序号>.in/.out`。答案是否最优需在数据说明中注明，不能仅凭扩展名认定。

编译产物、临时脚本、过期对照程序和重复归档不纳入仓库。运行时将这些文件写入 `algorithms/<版本>/local/` 或 `generators/bin/`；本地随机输入和逐例输出写入 `data/local/`，这些目录均由 Git 忽略。需要长期保留的汇总结果整理到对应版本的 `results/`，无需保留整套临时工作目录。

## 算法目录

| 目录 | 主要内容 |
| --- | --- |
| [0_greedy](algorithms/0_greedy/) | 简单价格选择、修复与单点改进 |
| [0_dp](algorithms/0_dp/) | 小范围联合 DP 重选 |
| [0_beam](algorithms/0_beam/) | 大范围近似状态重选 |
| [1_exchange](algorithms/1_exchange/) | 可行解上的多对象交换 |
| [2_bounded](algorithms/2_bounded/) | 有界多对象搜索 |
| [3_residue](algorithms/3_residue/) | 精确资源总量的同余剪枝 |
| [4_combined](algorithms/4_combined/) | 合并同余预处理与有界交换 |
| [5_repeat](algorithms/5_repeat/) | 连续多轮双点改进 |
| [6_verified](algorithms/6_verified/) | 合并后的验证快照 |
| [7_bounds](algorithms/7_bounds/) | 多方向下界与完整核心缓存 |
| [8_interval](algorithms/8_interval/) | 窄区间同余必要条件 |
| [9_schedule](algorithms/9_schedule/) | 利用剩余时间轮换搜索核心 |
| [9_heap](algorithms/9_heap/) | 远端新增的按代价效率堆修复分支，尚未评测 |
| [10_profit](algorithms/10_profit/) | 成本修复、净收益选组与目标搜索合并实验 |
| [11_objective](algorithms/11_objective/) | 以第 9 版为基线迁入成本导向，保留第 9 版精修调度；独立对照见该版记录 |
| [12_hybrid](algorithms/12_hybrid/) | 资源下界与混合搜索、重复结构批量交换；data 全量测试及复现见该版记录 |
| [13_prices](algorithms/13_prices/) | 指数括界与坐标二分资源价格，批量生成全局候选，补足大规模协同收益 |
| [14_mixture](algorithms/14_mixture/) | 冻结的重叠成员混合批量交换；按请求直接上传，超时与未验事项见记录 |
| [15_threshold](algorithms/15_threshold/) | 本地阈值合并版改名发布；结合第 12 版批量交换与第 13 版价格阈值，含完整测试记录 |

当前入口为 [14_mixture/14.cpp](algorithms/14_mixture/14.cpp)，接口和提交单文件生成工具直接引用它。该版以第 13 版为基线，增加允许对象集合重叠的混合方案批量交换。核心已冻结，按用户要求直接上传；[算法说明](algorithms/14_mixture/14_report.md)及[测试记录](algorithms/14_mixture/14_test.md)保留收益、退步、超时和未完成项目。

第 10 版原测试记录仅覆盖独立正确性检查，不声称普遍提分；与第 9、11 版的同期性能对照另见第 11 版记录。第 1～9 版保留原始算法源码、主要说明与测试结果，过期单文件及辅助资料可从对应测试记录列出的 Git 提交恢复。历史分数只属于当时版本。

第 11 版是从第 9 版出发的独立实验，关注最终总代价：原修复与成本修复按完成后的目标竞争、净收益选组和允许中间增价的多对象改进。开发对照后保留原 DP 前缀压缩和起点池。独立新种子验收按每例三轮中位数对比第 9 版为 10 改善、7 相同、0 退步；逐轮仍有波动。该版已归档，当前提交入口见第 13 版。同期性能对照及适用限制见 [第 11 版测试记录](algorithms/11_objective/11_test.md)。

## 编译与验证

需要支持 128 位整数的 GNU C++17。在仓库根目录运行：

```powershell
New-Item -ItemType Directory -Force algorithms/14_mixture/local

g++ -std=c++17 -O2 algorithms/14_mixture/14.cpp -o algorithms/14_mixture/local/solver.exe
python contestant_v1_2_r1/tools/make_submission.py
g++ -std=c++17 -O2 contestant_v1_2_r1/submission.cpp -o algorithms/14_mixture/local/submission.exe

python algorithms/14_mixture/tests/harness.py --checks
node generators/check.mjs data/sample/sample_1.in data/sample/sample_1.out
```

独立算法不加参数读取早期格式，加 `--fallback-input` 读取带保底方案的正式格式。官方提交程序直接读取正式格式，无需该参数。数据及见证的用途见 [data/README.md](data/README.md)；生成方法见 [generators/README.md](generators/README.md)。

官方公开数据纳入仓库。独立随机开发集、逐例运行产物及编译文件仍写入忽略目录；这次整理没有使用官方数据调参或重新评分。
