# 目录整理验证

这次仅整理文件布局和补齐工具入口，`algorithms/baseline_hybrid.cpp` 的算法源码 SHA256 与已有验证报告一致，没有借整理目录修改搜索逻辑。

- 五个算法版本及两个 C++ 生成器均编译成功。队友简易生成器保留了一处已有的有符号/无符号比较警告。
- 新的运行入口通过三项 smoke 检查，240 组小数据枚举对拍全部通过。
- 提交的 91 份小型输入逐份核对 SHA256；运行得到 90/91 合法，保留的失败是 `data/fixtures/generalization/random-48-2-5011.in`。
- 生成器的 48 种小配置、96 个用例和 12 项非法参数检查通过，固定种子复现通过。
- 从配方重新生成 `suite/A-2.in`、`extreme/n20.in`、`checks/A-extreme-hard-4.in`，见证校验及历史输入 SHA256 均匹配。
- 仓库原有多文件工程逐文件核对后完整保留在 `archive/engineering/`。现有提交历史保留。

原始汇总见 [packaging.json](packaging.json)。新工具的完整运行记录在本地 `reports/local/`，不提交 Git。大数据、二进制和临时输出均已配置 Git 忽略；仓库提交生成参数与小型回归快照。
