# 数据与复现

`fixtures/` 是提交 Git 的小型输入快照，`generated/` 是忽略的本地生成目录。整理时没有删除原始大数据，全部保留在 `generated/`。生成脚本写入 `generated/`，不会修改快照。

| 数据族 | 历史输入数 | 提交的小型快照数 | 内容 |
| --- | ---: | ---: | --- |
| checks | 48 | 48 | 小规模、时延、两阶段、决胜及紧预算 |
| suite | 20 | 12 | A～F 不同规模 |
| extreme | 5 | 2 | 极端方案与随机中档 |
| extreme20 | 20 | 0 | 20 组十万对象加强数据，约 1.5 GB |
| adversarial | 13 | 13 | 已知反例及 1 份对照 |
| generalization | 16 | 16 | 另外固定种子的紧预算数据 |

每个输入是 `.in`。配套 `.in.witness.out` 是已知可行方案，不保证最优；`.in.meta.json` 保存生成参数和精确资源统计。独立检查：

```sh
node tools/validate_gen.mjs data/fixtures/adversarial/small9_perturbed.in
```

`manifest.json` 记录 122 份输入的原始字节 SHA256、大小、小型快照位置和生成参数位置。快照只按大小筛选，不按求解器是否通过筛选，因此保留了 `generalization/random-48-2-5011.in` 等仍然失败的输入。

## 按参数恢复

先构建生成器，再选择单个输入或整组：

```sh
node tools/build.mjs gen_strong
node generators/reproduce.mjs suite/A-2.in
node generators/reproduce.mjs extreme/n100000.in
node generators/reproduce.mjs extreme20
```

生成器会校验见证并核对历史输入 SHA256。输出默认写到 `data/generated/`，同名文件会覆盖。测试复现而不覆盖本地数据：

```sh
node generators/reproduce.mjs suite/A-2.in --out-dir build/reproduced
```

参数与完整见证统计保存在 `recipes/`。未指定输入时脚本只打印用法，不会直接生成 GB 级数据。`generators/extreme20.mjs` 也可以一次生成全部 20 组并行校验；运行前需要准备足够磁盘空间。

对抗与额外紧预算数据采用单独的固定种子生成器：

```sh
node generators/adversarial.mjs
node generators/adversarial.mjs --family generalization
```

两者同样只写 `generated/`，不运行求解器。生成逻辑与失败原因见 [对抗数据说明](../docs/testing/adversarial.md)。
