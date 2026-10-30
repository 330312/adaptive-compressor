# 自适应压缩策略优化：参赛选手材料 v1.2-r1

本包可向参赛者提供。数据为抽象算法A/B/C的合成参数，不需要真实压缩或原始业务数据。输入协议兼容带FallbackOptionId的v1.1。本次只整理和补齐发布材料，不改变已有输入、目标或优化权重。

先读docs/01_PROBLEM_zh.md（完整题面），国际参赛者可读docs/01_PROBLEM_en.md与docs/05_QUICKSTART_en.md；格式重点见docs/02_FORMAT_AND_FALLBACK.md，代码使用见docs/03_STARTER_AND_SUBMISSION.md。

```bash
make
./bin/solution < samples/sample.in > candidate.out
python3 tools/checker.py samples/sample.in candidate.out
python3 tools/check_suite.py ./bin/baseline --suite optimization --report report.json
```

内容：完整中英文题面；36个基础公开练习与16个优化公开测试；示例输出与公开目标；C++17数据结构、读写框架、fallback起点、指标函数；基础改进算法；单例checker和公开批量检查工具；单文件提交生成器；方案说明模板。

优化集公开部分满分15，隐藏部分35，总优化分50。36个练习不叠加优化权重。剩余评分细则、正式机器、编译命令和资源上限以主办方赛前公告为准；本地检查不等于完整正式评测。

最终公开公告应明确哪种语言的题面具有解释优先级。此包不含隐藏输入、隐藏答案、生成种子、强参考算法、最优性证明或内部标定报告。SHA256SUMS可用于文件完整性校验。
