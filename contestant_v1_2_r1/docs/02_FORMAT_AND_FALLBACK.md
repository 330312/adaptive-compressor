# 数据格式和保底字段

输入协议为v1.1，材料版本为v1.2-r1，两者不是冲突版本。原始最早题稿没有FallbackOptionId，本包统一使用带该字段的格式；旧格式不能直接混读。

|层次|字段|后续读取|
|---|---|---|
|文件|Q|读取Q个用例|
|用例|N Capacity CompressBudget Wr Wc Ws|读取N个对象|
|对象|ObjectId DataType OriginalBytes AccessFrequency Priority MaxRestoreLatency OptionCount FallbackOptionId|读取OptionCount个候选|
|候选|OptionId StageCount|读取StageCount行阶段，0时无阶段行|
|阶段|AlgorithmId InputBytes OutputBytes CompressTimeNs DecompressTimeNs|继续下一阶段或下一候选|

FallbackOptionId是当前对象的一个OptionId，不是候选下标、算法编号或必须选择的方案。所有对象选择各自fallback后，整体一定满足容量、压缩时间和恢复时延限制。它可能包含压缩，也可能不压缩；它只保证可行。

Obj1的FallbackOptionId=7、Obj2的FallbackOptionId=3，意味着初始解分别选择这两个候选。不能因此认为任意对象的方案7或3都能组成可行解。

输入提供逐阶段大小，最终压缩比由OriginalBytes/末阶段OutputBytes计算，不另给压缩比列。AB和BA结果独立，不能用单阶段压缩比推算组合。

必须保留候选中的恢复超限信息并在选择时过滤，或者读入后删除这类候选。不存在阶段结构损坏的正式输入。数据类型不是固定算法映射规则。

准确范围、公式、输出约束以01_PROBLEM_zh.md / 01_PROBLEM_en.md为准。
