# 实验报告说明

- `fuzz.json`：最终源码构建后，300 个固定种子小规模实例，逐方法与独立 BigInt 枚举比较。
- `regression.json`：58 项确定性回归检查结果；另有 C++ unit_tests。
- `benchmark.json`：十万对象、十候选的合成实验；其中每族只跑一个种子，不代表统计性能保证。
- `memory.json`：Windows 单独运行 solver 的进程采样；不等同于 Linux RSS。
- `failure-greedy-151.in/.txt`：开发早期 LCG 生成器版本保存的单起点修复失败例，保留供反例研究；不是当前 Mulberry32 种子 151，也不计入最终 300 例报告。

机器：Intel Core i7-1165G7 @ 2.80GHz，8 逻辑处理器，Windows x64；GCC 15.2.0，`-std=c++17 -O2`，Node.js v24.11.1。测量日期：2026-10-15。

最终小规模结果：exact/dp/auto 均 300/300 与完整最优决胜键一致。greedy 合法 300/300、完整最优 290/300；dual 合法 300/300、完整最优 293/300。dual 平均 J 相对差距约 0.718%，最大约 101.09%，说明平均值不能代表最坏表现。这些都是合成数据结果，不是官方成绩。

最终大规模报告只测默认 auto：`node tools/benchmark.mjs build/solver.exe 100000 1 1000 mixed,space,time,loose,ties,tight,coupled auto`。脚本默认不指定方法时会连同 greedy、dual 一起对照。

这轮七族各一例，auto 有 6/7 找到可行解；coupled 未找到，不能宣称大规模可行率 100%。七次端到端时间约 1.44～2.51 秒。默认的 1000ms 只是搜索软预算，没有包含解析、剪枝与输出，因此未稳定达到题面建议的 2 秒。

`failure-coupled-100000.in` 是已知可行但默认配置失败的输入，可交给 A/B 分析。大型临时输入不纳入 Git；在仓库根目录执行 `node tools/generate.mjs reports/failure-coupled-100000.in 100000 1 10 coupled` 即可复现。Windows 单独一次内存采样约 136.2 MiB，耗时约 2.76 秒，见 memory.json；不能由此推出其他输入/正式平台也满足内存限制。

针对同一 coupled 失败例，另将搜索软预算增至 5000ms 复测，仍返回退出码 2、未找到可行解。这表明不能仅靠增加时间来声称解决；价格分界处同价候选混选与可行性修复是具体后续研究点。

JSON 是可重跑覆盖的原始记录；不要把某次本机测试或峰值内存测量解释为官方性能保证。算法阶段软预算与端到端时间不同。
