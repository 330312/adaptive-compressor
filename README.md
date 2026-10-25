# 自适应压缩策略优化

第 15 题的单文件算法、中文说明、数据生成和独立校验工具。每个对象选择一个候选方案，在总空间、总压缩时间和单对象恢复时延约束下最小化综合代价。

推荐从 [通用混合算法](algorithms/baseline_hybrid.cpp) 和 [算法说明](docs/algorithms/hybrid.md) 开始。它使用资源价格、近似 DP、双资源折半搜索和大范围重选；不要求候选满足特定资源等式。大规模部分仍是启发式，没有任意输入的可行性或最优性保证。

## 算法版本

每个版本各用一个 C++ 文件，可以单独编译，不互相依赖。

| 名称 | 源码 | 主要方法 | 说明 |
| --- | --- | --- | --- |
| `baseline` | [baseline.cpp](algorithms/baseline.cpp) | 资源价格、贪心修复、单点改进 | [说明](docs/algorithms/baseline.md) |
| `dp` | [baseline_dp.cpp](algorithms/baseline_dp.cpp) | 小范围稀疏 DP 重选 | [说明](docs/algorithms/dp.md) |
| `beam` | [baseline_beam.cpp](algorithms/baseline_beam.cpp) | 千级到小组的分阶段近似 DP | [说明](docs/algorithms/beam.md) |
| `hybrid` | [baseline_hybrid.cpp](algorithms/baseline_hybrid.cpp) | 通用双资源折半搜索、大范围重选 | [说明](docs/algorithms/hybrid.md) |
| `face`（归档） | [baseline_hybrid_face.cpp](algorithms/archive/baseline_hybrid_face.cpp) | 资源等式检测、精确补差、有限 DFS | [历史分析](docs/archive/hybrid-face.md) |

远端已有的多文件工程完整保留在 [archive/engineering](archive/engineering)，包含模型实现、CMake、单测、三人分工和题面记录。它是独立工程；使用其工具时先进入该目录。

## 快速运行

需要 GCC/Clang（C++17、`__int128`）和 Node.js 18+，不需要 npm 依赖。原生 MSVC 不支持这里使用的 `__int128`。

在本仓库根目录运行：

```sh
node tools/build.mjs
node tools/run.mjs --solver hybrid --input data/sample.in --out build/sample.out
node tools/validate_gen.mjs data/sample.in build/sample.out
node tools/test.mjs smoke
```

默认构建 `hybrid` 和 `gen_strong`。构建全部算法和生成器：

```sh
node tools/build.mjs all
node tools/test.mjs oracle
```

程序保存在 `build/`；Windows 带 `.exe` 后缀，其他平台不带。Node 工具自动处理这些差异及中文路径。独立编译也可以：

```sh
g++ -std=c++17 -O2 algorithms/baseline_hybrid.cpp -o build/hybrid
```

默认按状态数、轮数和查询次数限制工作量，优先提高可行率。显式加搜索软时限：

```sh
node tools/run.mjs --solver hybrid --input data/sample.in --out build/sample.out -- --stats --search-ms 1800
```

**部分困难数据和十万规模数据超过 2 秒；限时会降低可行率。当前不是已通过官方评测的提交。**

## 数据与生成器

- [gen_simple.cpp](generators/gen_simple.cpp)：队友手写的小生成器，固定规模、按当前时间设种子，仅提供输入。
- [gen_strong.cpp](generators/gen_strong.cpp)：固定种子、多规模、两阶段、恢复时延及双预算测试，提供可行见证。[参数说明](docs/generators/strong.md)
- [adversarial.mjs](generators/adversarial.mjs)：小型对抗数据及额外紧预算数据，仅生成和校验，不运行算法。
- [reproduce.mjs](generators/reproduce.mjs)：根据保存的参数恢复历史输入，并核对 SHA256。

仓库提交了 **91 份小型输入快照**及对应见证/元数据，位于 [data/fixtures](data/fixtures)。约 2 GB 的完整生成数据保留在本地 `data/generated/`，不提交 Git；122 份历史输入的大小、SHA256、快照和配方见 [data/manifest.json](data/manifest.json)。

```sh
node generators/reproduce.mjs suite/A-2.in
node generators/adversarial.mjs
node generators/adversarial.mjs --family generalization
```

恢复大数据及生成 20 组满规模输入前，请先看 [数据说明](data/README.md)。输入和见证一起保存；运行求解器时只传 `.in`。

## 测试与结果

```sh
node tools/test.mjs smoke
node tools/test.mjs oracle
node tools/test.mjs fixtures
node tools/test.mjs fixtures --family adversarial --repeat 3
node tools/check_gen.mjs
```

`oracle` 做 240 组独立枚举对拍，比较代价和全部决胜字段。`fixtures` 遍历所有小型输入，**包含已知未解难例**；任何失败都记录并返回非零，不把失败默认为通过。`generated` 模式遍历本地完整数据，耗时更长。输出和本次报告写入忽略的 `reports/local/`。

整理前的算法验证快照完整保留在 [reports/latest](reports/latest)，对应源码 SHA256 记录在报告中：已有 109 用例通过、已知反例及对照重复 39/39 通过、小数据对拍 240/240 一致；另外 16 组紧预算数据中 15 组通过。剩余失败、耗时和部分目标值回退见 [验证与限制](reports/latest/validation.md)。这些是人工数据实验，没有官方成绩。

## 目录

```text
algorithms/          单文件算法；archive/ 保留等式搜索版本
docs/                算法、生成器、对抗测试说明
generators/          数据生成和历史数据复现
tools/               构建、运行、独立校验与测试
data/fixtures/       提交的小型输入和可行见证
data/recipes/        历史生成参数
data/generated/      本地大数据，Git 忽略
reports/latest/      通用混合算法的验证快照
reports/history/     早期版本及限时实验记录
reports/local/       本次运行产物，Git 忽略
archive/engineering/ 保留远端已有的独立工程
build/               可再生成的程序，Git 忽略
```
