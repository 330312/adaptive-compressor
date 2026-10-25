# generated 数据测试报告

日期：2026-10-25（北京时间）。

数据目录：`code/generated`。完整结果：[generated测试结果.json](baselines.json)。

## 测试方法

- 三个程序使用相同的 C++17、`-O2` 编译参数，串行运行；DP、Beam 使用默认搜索预算。
- 求解器仅接收 `.in`。用独立流式 BigInt 校验逐阶段重算空间、时间、恢复时延和代价，检查对象顺序与方案编号。
- 配套见证也独立校验，并与元数据核对。见证证明输入有解，不代表最优解；下表不是官方得分。
- 多用例文件提前退出而未输出的用例，另拆成单用例输入补测。合法文件数按整份输入运行结果统计；合法用例数包含逐例补测结果，不能把后续未执行用例直接判断为搜索失败。
- 耗时为整个进程运行时间，包含输入、搜索和输出，不包含编译、独立校验；单次运行不用于证明稳定性能。每份输入超时上限 30 秒。
- `checks` 有 42 份、84 个用例，全部为 N=7；`suite` 有 20 份、20 个用例；`extreme` 有 5 份、5 个用例。

## 总体结果

| 程序 | 合法文件 | 合法用例（含补测） | 未找到解的文件 | 非法输出文件 | 超时文件 | 整份输入总运行秒数 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 49/67 | 78/109 | 18 | 0 | 0 | 19.93 |
| baseline_dp | 49/67 | 78/109 | 18 | 0 | 0 | 20.80 |
| baseline_beam | 55/67 | 90/109 | 12 | 0 | 0 | 26.30 |

## 分目录结果

| 目录 | baseline 合法文件 | baseline_dp 合法文件 | baseline_beam 合法文件 |
| --- | ---: | ---: | ---: |
| checks | 29/42 | 29/42 | 35/42 |
| suite | 15/20 | 15/20 | 15/20 |
| extreme | 5/5 | 5/5 | 5/5 |

## 全部文件的合法性与耗时

单元格表示“合法用例数/用例数；整份输入运行秒数”。未找到解与输出非法分开标注。

| 输入文件 | N | 用例数 | baseline | baseline_dp | baseline_beam |
| --- | ---: | ---: | --- | --- | --- |
| [checks/A-auto-1.in](../../data/fixtures/checks/A-auto-1.in) | 7/7 | 2 | 2/2；0.196s | 2/2；0.180s | 2/2；0.179s |
| [checks/A-auto-4.in](../../data/fixtures/checks/A-auto-4.in) | 7/7 | 2 | 2/2；0.040s | 2/2；0.053s | 2/2；0.030s |
| [checks/A-balanced-1.in](../../data/fixtures/checks/A-balanced-1.in) | 7/7 | 2 | 2/2；0.036s | 2/2；0.045s | 2/2；0.041s |
| [checks/A-balanced-4.in](../../data/fixtures/checks/A-balanced-4.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.051s；未找到解 | 0/2（逐例 0/2）；0.047s；未找到解 | 2/2；0.040s |
| [checks/A-extreme-4.in](../../data/fixtures/checks/A-extreme-4.in) | 7/7 | 2 | 2/2；0.035s | 2/2；0.041s | 2/2；0.050s |
| [checks/A-ties-1.in](../../data/fixtures/checks/A-ties-1.in) | 7/7 | 2 | 2/2；0.048s | 2/2；0.064s | 2/2；0.036s |
| [checks/A-ties-4.in](../../data/fixtures/checks/A-ties-4.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.026s；未找到解 | 0/2（逐例 0/2）；0.027s；未找到解 | 2/2；0.038s |
| [checks/B-auto-1.in](../../data/fixtures/checks/B-auto-1.in) | 7/7 | 2 | 2/2；0.031s | 2/2；0.029s | 2/2；0.026s |
| [checks/B-auto-4.in](../../data/fixtures/checks/B-auto-4.in) | 7/7 | 2 | 2/2；0.028s | 2/2；0.032s | 2/2；0.029s |
| [checks/B-balanced-1.in](../../data/fixtures/checks/B-balanced-1.in) | 7/7 | 2 | 2/2；0.028s | 2/2；0.027s | 2/2；0.035s |
| [checks/B-balanced-4.in](../../data/fixtures/checks/B-balanced-4.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.031s；未找到解 | 0/2（逐例 0/2）；0.029s；未找到解 | 2/2；0.030s |
| [checks/B-extreme-4.in](../../data/fixtures/checks/B-extreme-4.in) | 7/7 | 2 | 2/2；0.031s | 2/2；0.030s | 2/2；0.028s |
| [checks/B-ties-1.in](../../data/fixtures/checks/B-ties-1.in) | 7/7 | 2 | 2/2；0.037s | 2/2；0.036s | 2/2；0.119s |
| [checks/B-ties-4.in](../../data/fixtures/checks/B-ties-4.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.304s；未找到解 | 0/2（逐例 0/2）；0.034s；未找到解 | 2/2；0.029s |
| [checks/C-auto-1.in](../../data/fixtures/checks/C-auto-1.in) | 7/7 | 2 | 2/2；0.025s | 2/2；0.028s | 2/2；0.026s |
| [checks/C-auto-4.in](../../data/fixtures/checks/C-auto-4.in) | 7/7 | 2 | 2/2；0.028s | 2/2；0.031s | 2/2；0.029s |
| [checks/C-balanced-1.in](../../data/fixtures/checks/C-balanced-1.in) | 7/7 | 2 | 2/2；0.027s | 2/2；0.036s | 2/2；0.026s |
| [checks/C-balanced-4.in](../../data/fixtures/checks/C-balanced-4.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.029s；未找到解 | 0/2（逐例 0/2）；0.035s；未找到解 | 2/2；0.071s |
| [checks/C-extreme-4.in](../../data/fixtures/checks/C-extreme-4.in) | 7/7 | 2 | 2/2；0.040s | 2/2；0.035s | 2/2；0.048s |
| [checks/C-ties-1.in](../../data/fixtures/checks/C-ties-1.in) | 7/7 | 2 | 2/2；0.034s | 2/2；0.036s | 2/2；0.057s |
| [checks/C-ties-4.in](../../data/fixtures/checks/C-ties-4.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.053s；未找到解 | 0/2（逐例 0/2）；0.043s；未找到解 | 2/2；0.039s |
| [checks/D-auto-1.in](../../data/fixtures/checks/D-auto-1.in) | 7/7 | 2 | 2/2；0.056s | 2/2；0.093s | 2/2；0.035s |
| [checks/D-auto-10.in](../../data/fixtures/checks/D-auto-10.in) | 7/7 | 2 | 2/2；0.036s | 2/2；0.119s | 2/2；0.080s |
| [checks/D-balanced-1.in](../../data/fixtures/checks/D-balanced-1.in) | 7/7 | 2 | 2/2；0.035s | 2/2；0.043s | 2/2；0.042s |
| [checks/D-balanced-10.in](../../data/fixtures/checks/D-balanced-10.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.040s；未找到解 | 0/2（逐例 0/2）；0.038s；未找到解 | 0/2（逐例 0/2）；0.064s；未找到解 |
| [checks/D-extreme-10.in](../../data/fixtures/checks/D-extreme-10.in) | 7/7 | 2 | 2/2；0.032s | 2/2；0.132s | 2/2；0.089s |
| [checks/D-ties-1.in](../../data/fixtures/checks/D-ties-1.in) | 7/7 | 2 | 2/2；0.047s | 2/2；0.041s | 2/2；0.053s |
| [checks/D-ties-10.in](../../data/fixtures/checks/D-ties-10.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.039s；未找到解 | 0/2（逐例 0/2）；0.043s；未找到解 | 0/2（逐例 0/2）；0.066s；未找到解 |
| [checks/E-auto-1.in](../../data/fixtures/checks/E-auto-1.in) | 7/7 | 2 | 2/2；0.042s | 2/2；0.040s | 2/2；0.041s |
| [checks/E-auto-10.in](../../data/fixtures/checks/E-auto-10.in) | 7/7 | 2 | 2/2；0.051s | 2/2；0.096s | 2/2；0.090s |
| [checks/E-balanced-1.in](../../data/fixtures/checks/E-balanced-1.in) | 7/7 | 2 | 2/2；0.029s | 2/2；0.032s | 2/2；0.029s |
| [checks/E-balanced-10.in](../../data/fixtures/checks/E-balanced-10.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.232s；未找到解 | 0/2（逐例 0/2）；0.124s；未找到解 | 0/2（逐例 0/2）；0.103s；未找到解 |
| [checks/E-extreme-10.in](../../data/fixtures/checks/E-extreme-10.in) | 7/7 | 2 | 2/2；0.033s | 2/2；0.138s | 2/2；0.075s |
| [checks/E-ties-1.in](../../data/fixtures/checks/E-ties-1.in) | 7/7 | 2 | 2/2；0.032s | 2/2；0.032s | 2/2；0.029s |
| [checks/E-ties-10.in](../../data/fixtures/checks/E-ties-10.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.032s；未找到解 | 0/2（逐例 0/2）；0.034s；未找到解 | 0/2（逐例 0/2）；0.076s；未找到解 |
| [checks/F-auto-1.in](../../data/fixtures/checks/F-auto-1.in) | 7/7 | 2 | 2/2；0.039s | 2/2；0.032s | 2/2；0.031s |
| [checks/F-auto-10.in](../../data/fixtures/checks/F-auto-10.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.030s；未找到解 | 0/2（逐例 0/2）；0.027s；未找到解 | 0/2（逐例 0/2）；0.053s；未找到解 |
| [checks/F-balanced-1.in](../../data/fixtures/checks/F-balanced-1.in) | 7/7 | 2 | 2/2；0.030s | 2/2；0.060s | 2/2；0.034s |
| [checks/F-balanced-10.in](../../data/fixtures/checks/F-balanced-10.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.036s；未找到解 | 0/2（逐例 0/2）；0.031s；未找到解 | 0/2（逐例 0/2）；0.057s；未找到解 |
| [checks/F-extreme-10.in](../../data/fixtures/checks/F-extreme-10.in) | 7/7 | 2 | 2/2；0.034s | 2/2；0.128s | 2/2；0.053s |
| [checks/F-ties-1.in](../../data/fixtures/checks/F-ties-1.in) | 7/7 | 2 | 2/2；0.026s | 2/2；0.041s | 2/2；0.032s |
| [checks/F-ties-10.in](../../data/fixtures/checks/F-ties-10.in) | 7/7 | 2 | 0/2（逐例 0/2）；0.036s；未找到解 | 0/2（逐例 0/2）；0.032s；未找到解 | 0/2（逐例 0/2）；0.064s；未找到解 |
| [suite/A-1.in](../../data/fixtures/suite/A-1.in) | 1 | 1 | 1/1；0.041s | 1/1；0.041s | 1/1；0.037s |
| [suite/A-2.in](../../data/fixtures/suite/A-2.in) | 20 | 1 | 1/1；0.042s | 1/1；0.054s | 1/1；0.051s |
| [suite/B-1.in](../../data/fixtures/suite/B-1.in) | 1 | 1 | 1/1；0.057s | 1/1；0.045s | 1/1；0.037s |
| [suite/B-2.in](../../data/fixtures/suite/B-2.in) | 100 | 1 | 1/1；0.048s | 1/1；0.034s | 1/1；0.031s |
| [suite/B-3.in](../../data/fixtures/suite/B-3.in) | 200 | 1 | 1/1；0.040s | 1/1；0.044s | 1/1；0.036s |
| [suite/C-1.in](../../data/fixtures/suite/C-1.in) | 1 | 1 | 1/1；0.038s | 1/1；0.057s | 1/1；0.038s |
| [suite/C-2.in](../../data/fixtures/suite/C-2.in) | 500 | 1 | 1/1；0.055s | 1/1；0.055s | 1/1；0.467s |
| [suite/C-3.in](../../data/fixtures/suite/C-3.in) | 1000 | 1 | 0/1；0.051s；未找到解 | 0/1；0.036s；未找到解 | 0/1；0.339s；未找到解 |
| [suite/C-4.in](../../data/fixtures/suite/C-4.in) | 1000 | 1 | 1/1；0.041s | 1/1；0.046s | 1/1；0.261s |
| [suite/D-1.in](../../data/fixtures/suite/D-1.in) | 1 | 1 | 1/1；0.033s | 1/1；0.039s | 1/1；0.035s |
| [suite/D-2.in](../../data/recipes/suite/D-2.in.meta.json) | 5000 | 1 | 1/1；0.146s | 1/1；0.242s | 1/1；0.420s |
| [suite/D-3.in](../../data/recipes/suite/D-3.in.meta.json) | 10000 | 1 | 0/1；0.263s；未找到解 | 0/1；0.331s；未找到解 | 0/1；0.897s；未找到解 |
| [suite/D-4.in](../../data/recipes/suite/D-4.in.meta.json) | 10000 | 1 | 1/1；0.265s | 1/1；0.281s | 1/1；0.540s |
| [suite/D-5.in](../../data/recipes/suite/D-5.in.meta.json) | 10000 | 1 | 1/1；0.305s | 1/1；0.319s | 1/1；0.592s |
| [suite/E-1.in](../../data/fixtures/suite/E-1.in) | 1 | 1 | 1/1；0.027s | 1/1；0.027s | 1/1；0.026s |
| [suite/E-2.in](../../data/recipes/suite/E-2.in.meta.json) | 50000 | 1 | 1/1；1.487s | 1/1；1.292s | 1/1；1.595s |
| [suite/E-3.in](../../data/recipes/suite/E-3.in.meta.json) | 100000 | 1 | 0/1；3.232s；未找到解 | 0/1；3.661s；未找到解 | 0/1；4.065s；未找到解 |
| [suite/E-4.in](../../data/recipes/suite/E-4.in.meta.json) | 100000 | 1 | 1/1；2.603s | 1/1；2.807s | 1/1；3.080s |
| [suite/F-1.in](../../data/fixtures/suite/F-1.in) | 20 | 1 | 0/1；0.025s；未找到解 | 0/1；0.029s；未找到解 | 0/1；0.103s；未找到解 |
| [suite/F-2.in](../../data/recipes/suite/F-2.in.meta.json) | 100000 | 1 | 0/1；2.550s；未找到解 | 0/1；2.574s；未找到解 | 0/1；2.709s；未找到解 |
| [extreme/n1000.in](../../data/fixtures/extreme/n1000.in) | 1000 | 1 | 1/1；0.050s | 1/1；0.116s | 1/1；0.801s |
| [extreme/n10000.in](../../data/recipes/extreme/n10000.in.meta.json) | 10000 | 1 | 1/1；0.497s | 1/1；0.346s | 1/1；1.089s |
| [extreme/n100000-wide.in](../../data/recipes/extreme/n100000-wide.in.meta.json) | 100000 | 1 | 1/1；3.035s | 1/1；2.995s | 1/1；3.318s |
| [extreme/n100000.in](../../data/recipes/extreme/n100000.in.meta.json) | 100000 | 1 | 1/1；2.841s | 1/1；2.958s | 1/1；3.357s |
| [extreme/n20.in](../../data/fixtures/extreme/n20.in) | 20 | 1 | 1/1；0.035s | 1/1；0.095s | 1/1；0.168s |

## suite / extreme 的代价比较

仅比较整份输入合法时的总代价。最后一列为 Beam 相对可行见证的代价降低比例，正数表示更低；不是相对最优解的差距。

| 输入文件 | 见证代价 | baseline | baseline_dp | baseline_beam | Beam 比见证降低 |
| --- | ---: | ---: | ---: | ---: | ---: |
| suite/A-1.in | 16408124476350 | 13304834196870 | 13304834196870 | 13304834196870 | 18.913% |
| suite/A-2.in | 385928817754280 | 284674938432733 | 284674938432733 | 284674938432733 | 26.236% |
| suite/B-1.in | 13210071428512 | 13210071428512 | 13210071428512 | 13210071428512 | 0.000% |
| suite/B-2.in | 1716743164041738 | 1341705166649939 | 1341705166649939 | 1341705166649939 | 21.846% |
| suite/B-3.in | 3500904411993026 | 2795994931044109 | 2795994931044109 | 2795994931044109 | 20.135% |
| suite/C-1.in | 15144931778126 | 15144931778126 | 15144931778126 | 15144931778126 | 0.000% |
| suite/C-2.in | 8971057700556901 | 8246718870228597 | 8244592762746009 | 8245227448031992 | 8.091% |
| suite/C-3.in | 18037120726619860 | 未得到完整合法解 | 未得到完整合法解 | 未得到完整合法解 | — |
| suite/C-4.in | 17823858311698923 | 16209001675370061 | 16208689622172309 | 16209001675370061 | 9.060% |
| suite/D-1.in | 18076170285686 | 18076170285686 | 18076170285686 | 18076170285686 | 0.000% |
| suite/D-2.in | 83483398370496921 | 69627818733624643 | 69627262330756228 | 69626910224764981 | 16.598% |
| suite/D-3.in | 177760058775915028 | 未得到完整合法解 | 未得到完整合法解 | 未得到完整合法解 | — |
| suite/D-4.in | 166770792528018624 | 138974533372499692 | 138972065493885742 | 138969969570687023 | 16.670% |
| suite/D-5.in | 166783021002491186 | 138278721904149100 | 138278721904149100 | 138278721904149100 | 17.091% |
| suite/E-1.in | 15349984412560 | 15349984412560 | 15349984412560 | 15349984412560 | 0.000% |
| suite/E-2.in | 892383510774493137 | 761192765328825283 | 761192141116027351 | 761189446602679130 | 14.702% |
| suite/E-3.in | 1782031498898353838 | 未得到完整合法解 | 未得到完整合法解 | 未得到完整合法解 | — |
| suite/E-4.in | 1783816712393900416 | 1520029179826538077 | 1520028067390737501 | 1520022194188861325 | 14.788% |
| suite/F-1.in | 0 | 未得到完整合法解 | 未得到完整合法解 | 未得到完整合法解 | — |
| suite/F-2.in | 25066153519818660025603927000000 | 未得到完整合法解 | 未得到完整合法解 | 未得到完整合法解 | — |
| extreme/n1000.in | 14825627890403611 | 13576795434071466 | 13502849309343793 | 13285721101325373 | 10.387% |
| extreme/n10000.in | 150835179090310083 | 136993483566463101 | 136932780269234613 | 134338246984763925 | 10.937% |
| extreme/n100000-wide.in | 1373658801425397537318 | 1276216220642321005385 | 1276190158516409703323 | 1276059157135732411578 | 7.105% |
| extreme/n100000.in | 1514245916878454434 | 1366891476414670182 | 1366838572383002246 | 1364800100314801982 | 9.869% |
| extreme/n20.in | 315058263018064 | 291815815411756 | 286327866762793 | 285638084093696 | 9.338% |

## 结果解读

67 份文件包含 49 份内容不同的输入，部分 checks 配置内容重复。未输出用例共进行了 66 次单用例补测。

| 程序 | 与 baseline 同时合法的用例 | 代价更低 | 代价相同 | 代价更高 |
| --- | ---: | ---: | ---: | ---: |
| baseline_dp | 78 | 21 | 57 | 0 |
| baseline_beam | 78 | 20 | 58 | 0 |

该表只比较实际代价，不证明最优，也不判断同代价答案是否达到全局最优决胜项。

`suite/C-3.in`、`suite/D-3.in`、`suite/E-3.in`、`suite/F-1.in`、`suite/F-2.in` 三个程序都未找到可行解，但见证均通过独立校验。`checks` 中也存在 N=7 的失败输入，说明主要短板仍包含紧预算下的可行性搜索。

`extreme` 五份输入三个程序均得到合法解。两份十万规模 extreme 输入中，baseline_beam 整个进程分别约为 3.32 秒和 3.36 秒，超过题面建议的 2 秒。

### extreme 中 Beam 相对 baseline 的变化

| 文件 | 实际代价降低 | Beam 整个进程耗时 |
| --- | ---: | ---: |
| extreme/n1000.in | 2.1439% | 0.801s |
| extreme/n10000.in | 1.9382% | 1.089s |
| extreme/n100000-wide.in | 0.0123% | 3.318s |
| extreme/n100000.in | 0.1530% | 3.357s |
| extreme/n20.in | 2.1170% | 0.168s |

在 Beam 与小范围 DP 都合法的 78 个用例中，Beam 的实际代价有 9 个更低、67 个相同、2 个更高。因此不能认为 Beam 在每个用例上都更优。

## 未通过文件的诊断

- **checks/A-balanced-4.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/A-ties-4.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/B-balanced-4.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/B-ties-4.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/C-balanced-4.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/C-ties-4.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/D-balanced-10.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/D-ties-10.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/E-balanced-10.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/E-ties-10.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/F-auto-10.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/F-balanced-10.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **checks/F-ties-10.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **suite/C-3.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **suite/D-3.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **suite/E-3.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **suite/F-1.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。
- **suite/F-2.in**：
  - baseline：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_dp：search_failed；Case #1: heuristic failed to find a feasible solution。
  - baseline_beam：search_failed；Case #1: heuristic failed to find a feasible solution。

合法答案及失败时的部分输出保存在：`generated_runs`。完整 JSON 包含各用例实际代价、预算余量、程序返回码及搜索统计。
