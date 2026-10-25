# 三人分工

| 人员 | 负责方向 | 可以做的事情 |
|---|---|---|
| A | **精确算法与小规模求解** | 改进枚举、分支限界和 DP；研究剪枝与特殊情况；提供最优答案参照和局部精确重优化模块。 |
| B | **大规模启发式与优化** | 研究价格搜索、多起点和可行性修复；改进局部交换；结合 A 的精确模块提升大规模解的质量。 |
| C | **数据集、测试与工程** | 构建覆盖全面的数据集、强案例和反例；批量测试质量与性能；负责公共工程、正式接口适配和提交集成。 |

每人牵头一个方向，都可以提供 idea、改代码、监督 coding agent 并验证结果。协作方式：**A 提供精确工具与质量参照，B 改进大规模策略，C 用数据检验并完成工程集成**。

**[查看详细分工与具体例子](docs/02-三人分工.md)** · **[查看赛前与开赛后的安排](docs/03-赛前与赛后.md)**

# 第 15 题：自适应压缩策略优化

本项目依据工作区已归档的《面向多类型数据的自适应压缩策略优化》题面，实现赛前可完成的算法、校验、测试、实验工具和协作方案。**尚未获得正式赛包，也没有官方成绩。**

你们的算法竞赛背景与本题匹配：输入已给出各候选的真实测量结果，工作重点是双资源约束多重选择背包。无需训练模型、调用大模型 API、真的压缩模型或图像。两人分别牵头精确算法、大规模启发式，第三人负责数据集与测试并兼顾公共工程。

## 从这里开始

Windows 当前环境已经有 GCC 15.2、Node.js 24。无需 Python 和第三方算法库。

```powershell
git clone https://github.com/330312/adaptive-compressor.git
cd adaptive-compressor
./tools/build.ps1
# 使用 Node 启动求解器并保存结果，避免旧版 PowerShell 重定向编码差异。
node -e "const f=require('fs'),c=require('child_process');const r=c.spawnSync('./build/solver.exe',[],{input:f.readFileSync('data/sample.in'),encoding:'utf8'});if(r.status)throw Error(r.stderr);f.writeFileSync('reports/sample.out',r.stdout);console.error(r.stderr)"
node tools/validate.mjs data/sample.in reports/sample.out
node tools/regression.mjs build/solver.exe
node tools/fuzz.mjs build/solver.exe 300
node tools/benchmark.mjs build/solver.exe 100000 1
```

Linux/macOS 可用 GCC/Clang 编译；本实现依赖 `__int128`，不支持原生 MSVC。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/solver < data/sample.in > reports/sample.out
node tools/validate.mjs data/sample.in reports/sample.out
node tools/fuzz.mjs build/solver 200
```

本机 MinGW Makefiles 在含中文的绝对路径下构建失败，因此 Windows 提供使用相对源文件路径的 `tools/build.ps1`；这是已经实际验证的路径。

## 已实现的内容

| 内容 | 入口 | 性质 |
|---|---|---|
| 原题文本 I/O、阶段链检查、指标归一化 | `src/io.cpp` | 使用末阶段大小、阶段时间求和，过滤非法候选 |
| 代价、完整决胜规则、最终验算 | `src/model.cpp` | 所有最终比较使用整数 |
| 安全支配剪枝 | `prune` | 不改变最优值与决胜结果 |
| DFS 下界剪枝 | `--method exact` | 搜索完整才证明最优；限节点、限时、限深度 |
| 稀疏资源 DP | `--method dp` | 合并相同资源状态；状态上限触发则中止，无最优承诺 |
| 共享资源可行性起点 + 单轮目标选择与修复 | `--method greedy` | 可失败的工程参考，并非官方基线的逐字复刻 |
| 资源价格可行性搜索、目标拉格朗日价格、多起点、修复、单点/双点交换 | `--method dual` | 大规模启发式，无可行性/近似比保证 |
| 小实例精确、大实例启发式 | `--method auto`，默认 | 综合入口 |
| 独立 BigInt 校验器与枚举 oracle | `tools/reference.mjs` | 不调用 C++ 的解析、评分代码 |
| 固定种子生成、随机对拍与消融 | `tools/fuzz.mjs` | 精确算法连决胜都要与枚举一致 |
| 十万对象、十候选基准 | `tools/benchmark.mjs` | 记录合法率、端到端时间和代价 |

例如 `solver --method dual --ms 1000 --iterations 48`。默认搜索软预算 1000ms，为解析、剪枝与输出预留时间，但仍须目标环境压测。`--nodes` 设置 DFS 节点上限，`--states` 设置 DP 扩展层状态上限。日志写入 stderr，stdout 只包含原题规定输出。`proven_optimal=1` 表示完整精确搜索完成，或逐对象无约束最优组合恰好可行（此时可证明全局最优）。

`--ms` 是**每例算法搜索的软预算**，不包括解析、剪枝、输出，不能当成进程硬超时保证。相同代价的规则完全确定；若撞到墙钟截止时间，迭代次数可能变化，输出不保证跨机器一致。需要严格复现时设足够长时间，让固定迭代/节点限制先结束。

找不到可行解时返回退出码 2，stdout 不产生部分答案。该行为便于开发时阻断非法提交；正式评测没有“失败答案”协议，开赛后必须根据数据加强可行性搜索。题面“保证存在可行解”不能推出启发式一定找到。

## 阅读与模块边界

- [详细模型、算法、复杂度与后续路线](docs/01-模型与算法.md)
- [三个人各自需要负责的工作与验收](docs/02-三人分工.md)
- [剩余半个月的准备安排与开赛待确认事项](docs/03-赛前与赛后.md)
- [实验、测试与当前已知限制](docs/04-验证与限制.md)
- [正式接口接入清单](docs/05-正式赛包接入.md)

```text
原始输入 → io：阶段合法性与指标 → Instance/Option
                                  ↓
                 model：精确评分与比较 ← exact / dp / heuristic
                                  ↓
                     main：验算、事务式输出

原始输入 + 最终输出 → Node BigInt 独立校验器
```

算法只读取规范化的 `Instance`，不会自行解释阶段或业务类型。I/O、评分与策略分离；正式接口变化优先只改适配层。

源码、脚本、样例与文档都在本目录；`build` 是可重新生成的本地二进制。实验结果位于 `reports`。请先读实际结果，不把“有算法名”理解为“已经达到官方目标”。
