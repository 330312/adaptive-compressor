# 实验报告

- [latest/validation.md](latest/validation.md)：通用混合算法的验证、仍失败的输入及性能边界。
- `latest/regression.json`：已有 67 份输入、109 个用例的逐例结果。
- `latest/adversarial.json`、`latest/repeated.json`：已知反例及三次重复测试。
- `latest/generalization.json`：240 组枚举对拍、额外紧预算数据和普通随机数据。
- `history/`：价格基线、局部 DP、近似 DP、资源等式实现及限时实验的快照。
- `local/`：本次运行的输出与报告，不提交 Git。

历史数字保留，机器绝对路径已改为仓库相对路径。大输入通过 `data/recipes/` 恢复；历史 Markdown 表格中相应链接指向生成参数。旧的临时输出未发布，不能把快照路径当作仓库自带结果文件。

算法源码 SHA256 区分不同实验。`latest` 指对应这一阶段算法的验证快照，不表示不同机器、编译器和时间预算下必然重复同样的耗时或成功率。整理目录时算法源码保持不变，报告的原始代价、可行性和搜索统计没有重算或改写。
