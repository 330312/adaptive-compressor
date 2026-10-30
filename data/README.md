# 数据说明

`.in` 是输入，`.out` 是附带答案或可行见证；一般不能将 `.out` 当作最优答案。官方与 cohort 使用带 fallback 的正式格式，早期反例使用不带 fallback 的旧格式。

本次只整理文件，没有用这些数据选择算法参数或重新评估分数。

## 早期样例与反例

这些文件使用旧格式，独立算法运行时不加 `--fallback-input`。部分极端数值会超过正式发布包的数值范围，应作为整数和组合搜索压力检查，不能冒充官方合法输入。

| 输入 / 见证 | N | 特性 |
| --- | ---: | --- |
| [sample_1.in](sample/sample_1.in) / [.out](sample/sample_1.out) | 2 | 早期小样例；核对指标、编号与容量统计。 |
| [tight_1.in](tight/tight_1.in) / [.out](tight/tight_1.out) | 9 | 9 对象、每对象 10 个候选；紧预算加微扰，检查精确小规模搜索。 |
| [binary_1.in](binary/binary_1.in) / [.out](binary/binary_1.out) | 32 | 32 对象二选一、精确资源平衡；检查整数子集组合。 |
| [sparse_1.in](sparse/sparse_1.in) / [.out](sparse/sparse_1.out) | 48 | 48 对象二选一、无时间扰动；检查稀疏资源组合。 |
| [many_1.in](many/many_1.in) / [.out](many/many_1.out) | 20 | 20 对象、每对象 10 个候选、54 位数值跨度；检查大整数与多候选搜索。 |
| [unresolved_1.in](unresolved/unresolved_1.in) / [.out](unresolved/unresolved_1.out) | 18 | 18 对象、每对象 8 个候选、54 位跨度、大小变化与乱序；名称来自历史，不表示当前仍不可解。 |

## 多对象协同反例 `cohort/`

来自仓库压缩包，已解压并删除压缩包。每个降价对象需要多个释放空间的对象配合，fallback 恰好填满容量，压缩时间为零。检查单点、双点改进之外的联合重选。附带 JSON 给出构造参数，原始[构造说明](cohort/README.md)声称其目标由构造证明；其中旧程序的运行结果不代表当前版本。

| 输入 / 答案 | N | 协同组数 | 每组对象数 |
| --- | ---: | ---: | ---: |
| [cohort_C1000_k19.in](cohort/cohort_C1000_k19.in) / [.out](cohort/cohort_C1000_k19.out) | 19000 | 1000 | 19 |
| [cohort_C100_k19.in](cohort/cohort_C100_k19.in) / [.out](cohort/cohort_C100_k19.out) | 1900 | 100 | 19 |
| [cohort_C100_k49.in](cohort/cohort_C100_k49.in) / [.out](cohort/cohort_C100_k49.out) | 4900 | 100 | 49 |
| [cohort_C2000_k19.in](cohort/cohort_C2000_k19.in) / [.out](cohort/cohort_C2000_k19.out) | 38000 | 2000 | 19 |
| [cohort_C300_k19.in](cohort/cohort_C300_k19.in) / [.out](cohort/cohort_C300_k19.out) | 5700 | 300 | 19 |
| [cohort_C5000_k19.in](cohort/cohort_C5000_k19.in) / [.out](cohort/cohort_C5000_k19.out) | 95000 | 5000 | 19 |
| [cohort_C500_k19.in](cohort/cohort_C500_k19.in) / [.out](cohort/cohort_C500_k19.out) | 9500 | 500 | 19 |
| [cohort_C50_k29.in](cohort/cohort_C50_k29.in) / [.out](cohort/cohort_C50_k29.out) | 1450 | 50 | 29 |

## 官方公开数据 `official/`

完整复制发布包中的 `tests/`，另保留 `samples/` 的样例副本；各文件内容与发布包一致。共 52 份独立公开输入：36 份基础练习、16 份优化测试。样例是基础 A01 的重复，不另计独立用例。每例 `.json` 说明目标状态，`.out` 是合法示例，未必唯一最优。

基础 A～F 与优化 P/X/L/M 的覆盖范围以发布包 [测试说明](../contestant_v1_2_r1/docs/04_TESTS.md)为准；这里不推断未公开的构造细节。

| 输入 / 示例答案 | N | 候选总数 | 主要覆盖 |
| --- | ---: | ---: | --- |
| [L01_32](official/optimization/L01_32.in) / [.out](official/optimization/L01_32.out) | 32 | 320 | 双预算紧张 |
| [L04_256](official/optimization/L04_256.in) / [.out](official/optimization/L04_256.out) | 256 | 2560 | 双预算紧张 |
| [L07_2048](official/optimization/L07_2048.in) / [.out](official/optimization/L07_2048.out) | 2048 | 20480 | 双预算紧张 |
| [L10_16384](official/optimization/L10_16384.in) / [.out](official/optimization/L10_16384.out) | 16384 | 163840 | 双预算紧张 |
| [M01_128](official/optimization/M01_128.in) / [.out](official/optimization/M01_128.out) | 128 | 1280 | 不规则大规模输入 |
| [M04_1000](official/optimization/M04_1000.in) / [.out](official/optimization/M04_1000.out) | 1000 | 10000 | 不规则大规模输入 |
| [M07_8000](official/optimization/M07_8000.in) / [.out](official/optimization/M07_8000.out) | 8000 | 80000 | 不规则大规模输入 |
| [M10_50000](official/optimization/M10_50000.in) / [.out](official/optimization/M10_50000.out) | 50000 | 500000 | 不规则大规模输入 |
| [P01_24](official/optimization/P01_24.in) / [.out](official/optimization/P01_24.out) | 24 | 240 | 离散全局方案选择 |
| [P04_48](official/optimization/P04_48.in) / [.out](official/optimization/P04_48.out) | 48 | 480 | 离散全局方案选择 |
| [P07_72](official/optimization/P07_72.in) / [.out](official/optimization/P07_72.out) | 72 | 720 | 离散全局方案选择 |
| [P10_48](official/optimization/P10_48.in) / [.out](official/optimization/P10_48.out) | 48 | 480 | 离散全局方案选择 |
| [X01_18](official/optimization/X01_18.in) / [.out](official/optimization/X01_18.out) | 18 | 180 | 多对象资源补偿 |
| [X04_48](official/optimization/X04_48.in) / [.out](official/optimization/X04_48.out) | 48 | 480 | 多对象资源补偿 |
| [X07_384](official/optimization/X07_384.in) / [.out](official/optimization/X07_384.out) | 384 | 3840 | 多对象资源补偿 |
| [X10_3072](official/optimization/X10_3072.in) / [.out](official/optimization/X10_3072.out) | 3072 | 30720 | 多对象资源补偿 |
| [A01_original_example](official/practice/A01_original_example.in) / [.out](official/practice/A01_original_example.out) | 2 | 5 | 正式原样例 |
| [A02_none_is_optimal](official/practice/A02_none_is_optimal.in) / [.out](official/practice/A02_none_is_optimal.out) | 1 | 2 | 不压缩最优 |
| [A03_restore_filter](official/practice/A03_restore_filter.in) / [.out](official/practice/A03_restore_filter.out) | 1 | 3 | 恢复时延过滤 |
| [A04_global_capacity](official/practice/A04_global_capacity.in) / [.out](official/practice/A04_global_capacity.out) | 2 | 4 | 全局容量约束 |
| [A05_dual_resource](official/practice/A05_dual_resource.in) / [.out](official/practice/A05_dual_resource.out) | 2 | 6 | 空间与时间双预算 |
| [A06_order_ab_ba](official/practice/A06_order_ab_ba.in) / [.out](official/practice/A06_order_ab_ba.out) | 1 | 3 | AB 与 BA 顺序 |
| [B01_synthetic_20](official/practice/B01_synthetic_20.in) / [.out](official/practice/B01_synthetic_20.out) | 20 | 80 | 多对象容量约束 |
| [B02_synthetic_29](official/practice/B02_synthetic_29.in) / [.out](official/practice/B02_synthetic_29.out) | 29 | 116 | 多对象容量约束 |
| [B03_synthetic_38](official/practice/B03_synthetic_38.in) / [.out](official/practice/B03_synthetic_38.out) | 38 | 152 | 多对象容量约束 |
| [B04_synthetic_47](official/practice/B04_synthetic_47.in) / [.out](official/practice/B04_synthetic_47.out) | 47 | 188 | 多对象容量约束 |
| [B05_synthetic_56](official/practice/B05_synthetic_56.in) / [.out](official/practice/B05_synthetic_56.out) | 56 | 224 | 多对象容量约束 |
| [B06_synthetic_65](official/practice/B06_synthetic_65.in) / [.out](official/practice/B06_synthetic_65.out) | 65 | 260 | 多对象容量约束 |
| [C01_synthetic_64](official/practice/C01_synthetic_64.in) / [.out](official/practice/C01_synthetic_64.out) | 64 | 256 | 压缩时间及恢复时延 |
| [C02_synthetic_112](official/practice/C02_synthetic_112.in) / [.out](official/practice/C02_synthetic_112.out) | 112 | 448 | 压缩时间及恢复时延 |
| [C03_synthetic_160](official/practice/C03_synthetic_160.in) / [.out](official/practice/C03_synthetic_160.out) | 160 | 640 | 压缩时间及恢复时延 |
| [C04_synthetic_208](official/practice/C04_synthetic_208.in) / [.out](official/practice/C04_synthetic_208.out) | 208 | 832 | 压缩时间及恢复时延 |
| [C05_synthetic_256](official/practice/C05_synthetic_256.in) / [.out](official/practice/C05_synthetic_256.out) | 256 | 1024 | 压缩时间及恢复时延 |
| [C06_synthetic_304](official/practice/C06_synthetic_304.in) / [.out](official/practice/C06_synthetic_304.out) | 304 | 1216 | 压缩时间及恢复时延 |
| [D01_synthetic_128](official/practice/D01_synthetic_128.in) / [.out](official/practice/D01_synthetic_128.out) | 128 | 1280 | 两阶段组合顺序 |
| [D02_synthetic_128](official/practice/D02_synthetic_128.in) / [.out](official/practice/D02_synthetic_128.out) | 128 | 1280 | 两阶段组合顺序 |
| [D03_synthetic_128](official/practice/D03_synthetic_128.in) / [.out](official/practice/D03_synthetic_128.out) | 128 | 1280 | 两阶段组合顺序 |
| [D04_synthetic_256](official/practice/D04_synthetic_256.in) / [.out](official/practice/D04_synthetic_256.out) | 256 | 2560 | 两阶段组合顺序 |
| [D05_synthetic_256](official/practice/D05_synthetic_256.in) / [.out](official/practice/D05_synthetic_256.out) | 256 | 2560 | 两阶段组合顺序 |
| [D06_synthetic_256](official/practice/D06_synthetic_256.in) / [.out](official/practice/D06_synthetic_256.out) | 256 | 2560 | 两阶段组合顺序 |
| [E01_synthetic_1000](official/practice/E01_synthetic_1000.in) / [.out](official/practice/E01_synthetic_1000.out) | 1000 | 10000 | 规模与综合优化 |
| [E02_synthetic_1300](official/practice/E02_synthetic_1300.in) / [.out](official/practice/E02_synthetic_1300.out) | 1300 | 13000 | 规模与综合优化 |
| [E03_synthetic_1600](official/practice/E03_synthetic_1600.in) / [.out](official/practice/E03_synthetic_1600.out) | 1600 | 16000 | 规模与综合优化 |
| [E04_synthetic_1900](official/practice/E04_synthetic_1900.in) / [.out](official/practice/E04_synthetic_1900.out) | 1900 | 19000 | 规模与综合优化 |
| [E05_synthetic_2200](official/practice/E05_synthetic_2200.in) / [.out](official/practice/E05_synthetic_2200.out) | 2200 | 22000 | 规模与综合优化 |
| [E06_synthetic_100000](official/practice/E06_synthetic_100000.in) / [.out](official/practice/E06_synthetic_100000.out) | 100000 | 1000000 | 规模与综合优化 |
| [F01_minimum_size_max_budget](official/practice/F01_minimum_size_max_budget.in) / [.out](official/practice/F01_minimum_size_max_budget.out) | 1 | 1 | 最小规模与大预算 |
| [F02_free_restore_positive_compute](official/practice/F02_free_restore_positive_compute.in) / [.out](official/practice/F02_free_restore_positive_compute.out) | 1 | 3 | 零恢复成本与正压缩时间 |
| [F03_unsorted_ids](official/practice/F03_unsorted_ids.in) / [.out](official/practice/F03_unsorted_ids.out) | 1 | 3 | 编号乱序 |
| [F04_expand_original](official/practice/F04_expand_original.in) / [.out](official/practice/F04_expand_original.out) | 1 | 2 | 候选输出可能膨胀 |
| [F05_freq_zero_restore_tie](official/practice/F05_freq_zero_restore_tie.in) / [.out](official/practice/F05_freq_zero_restore_tie.out) | 1 | 3 | 访问频率为零与恢复时间决胜 |
| [F06_priority_tradeoff](official/practice/F06_priority_tradeoff.in) / [.out](official/practice/F06_priority_tradeoff.out) | 2 | 4 | 优先级与资源取舍 |
| [样例副本](official/samples/sample.in) | 2 | 5 | 与 A01 相同，不重复计数 |

## 本地生成数据 `local/`

保留本机此前生成的 235 份输入及见证，不纳入 Git，也不随仓库上传。包括紧预算、同余、稀疏组合、尺度压力和独立随机对照。逐份规模、参数与文件索引见本机 `local/README.md`；复现参数保存在 `generators/cases.json`，独立随机对照的生成规则在当前算法的 `tests/compare.py`。

| 数据族 | 用途 |
| --- | --- |
| `stress`、`controls`、`literature*` | 紧预算、资源取舍和整数结构压力 |
| `*-validation`、`validation` | 历次独立确认数据，具体构造以生成参数为准 |
| `incumbent_development*` | 成本与资源补偿的独立随机开发数据 |
| `incumbent_holdout*` | 独立种子验收数据，不等同于官方隐藏集 |

文件名中的 seed、组别及旧程序名只用于追踪来源，不应成为求解器分支条件。
