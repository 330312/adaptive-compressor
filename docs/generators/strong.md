# 第15题：不同规模的强数据生成器

源码为 [gen_strong.cpp](../../generators/gen_strong.cpp)，程序由 `node tools/build.mjs gen_strong` 构建到 `build/gen_strong.exe`（非 Windows 平台不带 `.exe`）。要求 C++17、GCC/Clang 和 `__int128`，支持 Windows 中文路径。队友的简易生成器单独保存在 `generators/gen_simple.cpp`。

20 组满规模加强版见 [extreme20 生成说明](extreme20.md)。使用 `extreme-hard` 模式和 `--jitter-ppm` 设置中档时间扰动，运行 `node generators/extreme20.mjs` 可生成并独立校验全部数据。

## 极端方案 + 随机中档 + 紧双预算（新增）

本次数据保存在 `data/generated/extreme/`，5 份输入均为每对象 10 个候选，包含不压缩、两种极端方案和 7 种中档方案。配套 `.witness.out` 是可行解，`.meta.json` 记录参数、精确资源统计及随机抽样结果；见证不保证最优。大文件的独立检查结果保存在该目录的 `validation.json`。

| 输入 | 对象数 | 均匀随机通过数 / 128 | 仅中档随机通过数 / 128 |
|---|---:|---:|---:|
| n20.in | 20 | 0 | 0 |
| n1000.in | 1000 | 0 | 2 |
| n10000.in | 10000 | 0 | 3 |
| n100000.in | 100000 | 0 | 0 |
| n100000-wide.in | 100000 | 0 | 1 |

构造方式（L 为每个对象的原始字节数，时间单位 ns）：

- 高压缩比极端：最终大小为 L 的 0.01%～0.1%，压缩时间为 20L～100L。
- 极快方案：最终大小为 L 的 99%～99.99%，压缩时间约 L/100000～L/10000。
- 中档方案：最终大小在 L 的 15%～85% 中随机抽取；时间为节省字节数乘以 0.9～1.1 的随机因子，形成有扰动的空间与时间取舍。
- 每对象随机选择一个中档方案植入可行见证，容量和压缩时间预算分别等于该组合的真实总大小、总时间，默认零松弛。其他可行解无需同时恰好取满预算。
- 两种极端和全部中档方案均满足恢复时延限制，避免极端方案被提前过滤。算法编号、两阶段次序和输入候选顺序均打乱。

每份数据另用独立随机数流抽样 128 个全候选均匀组合、128 个仅中档均匀组合，在元数据记录可行数量。抽样不改变输入生成；通过数用于观察紧度，不是对全部组合的证明，也不等于任何求解器的失败率。4 候选时只有一个中档选择，抽样中档组合必然就是见证；建议 D/E/F 使用 10 候选。

```powershell
# 复现标准十万对象强数据
build/gen_strong.exe --group E --mode extreme --n 100000 --options 10 --seed 20261025 --out data/generated/extreme/n100000.in
# 不同种子、大整数版本，F 默认 scale=1000
build/gen_strong.exe --group F --mode extreme --n 100000 --options 10 --seed 20261026 --out data/generated/extreme/n100000-wide.in
# 可以增加松弛作难度对照；100 表示 0.01%
build/gen_strong.exe --group E --mode extreme --n 100000 --seed 20261025 --slack-ppm 100 --out data/generated/extreme/relaxed.in
node tools/validate_gen.mjs data/generated/extreme/n100000.in
```

原有 `auto` 和 `--suite` 保留原模式；生成此类数据时显式指定 `--mode extreme`。

以下命令均在项目根目录运行。

## 编译与快速使用

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -Wconversion generators/gen_strong.cpp -o build/gen_strong.exe

# 小规模，方便精确算法对拍
build/gen_strong.exe --group A --n 12 --seed 1 --out data/generated/small.in

# 双预算冲突，有少量松弛
build/gen_strong.exe --group C --n 1000 --seed 2 --out data/generated/coupled.in

# 两阶段组合
build/gen_strong.exe --group D --n 10000 --seed 3 --out data/generated/stages.in

# 十万对象、百万候选，零松弛精确资源平衡
build/gen_strong.exe --group E --n 100000 --options 10 --mode balanced --seed 4 --out data/generated/hard.in

# 同一模式增加松弛，对比由难到易的变化
build/gen_strong.exe --group E --n 100000 --mode balanced --slack-ppm 100 --seed 4 --out data/generated/relaxed.in

# 大整数、恢复时延达限与超限1ns
build/gen_strong.exe --group F --n 100000 --seed 5 --out data/generated/boundary.in

# 一个文件含5例，每例200个对象
build/gen_strong.exe --group B --n 200 --cases 5 --seed 6 --out data/generated/multi.in

# 按截图比例生成20个文件：A/B/C/D/E/F各2/3/4/5/4/2份
build/gen_strong.exe --suite data/generated/suite --seed 20261025
```

指定 `--out xxx.in` 后自动生成：

- `xxx.in`：可交给求解器的输入。
- `xxx.in.witness.out`：一份已知可行输出，不承诺最优。
- `xxx.in.meta.json`：种子、构造参数、见证代价与资源统计。

也可以使用标准输出，`--witness` 单独指定见证文件。Windows 建议优先使用 `--out`，避免旧 PowerShell 重定向改变编码。

相同参数、相同版本会生成相同内容。现有输出文件会被覆盖；运行求解器时只传 `.in`，不要读取见证或元数据。

## 参数

| 参数 | 含义 | 默认 |
|---|---|---|
| `--group` | A/B/C/D/E/F | E |
| `--n` | 每个用例的对象数，不得超过所在组上限 | 所在组上限 |
| `--options` | 每个对象的候选数，包括不压缩 | A/B/C为4，D/E/F为10 |
| `--mode` | 见下一表 | auto |
| `--seed` | 0～9223372036854775807 | 20261025 |
| `--cases` | 一个输入文件中的用例数，1～100 | 1 |
| `--slack-ppm` | 两个见证预算的相对松弛，0～1000000；100表示0.01% | balanced/ties/boundary/extreme为0，其余100 |
| `--scale` | 原始大小、压缩大小及压缩时间的尺度，1～1000 | F为1000，其余1 |
| `--jitter-ppm` | 仅用于extreme-hard，中档压缩时间相对节省字节数的扰动上限，0～100000 | 100（±0.01%） |
| `--out` | 输入文件路径，自动创建父目录 | 标准输出 |
| `--witness` | 可行见证路径 | 指定out时自动保存 |
| `--suite` | 一键生成20份不同规模数据，只能与seed共同使用 | 不启用 |

组上限：A=20、B=200、C=1000、D=10000、E/F=100000。A/B/C最多4个候选，均为不压缩或单阶段；D/E/F最多10个候选，可以包含全部6种不同算法的两阶段排列。`--options 1` 是只有不压缩的退化格式测试，不是优化难例。

## 数据模式

| 模式 | 构造 | 用途 |
|---|---|---|
| independent | 容量与时间允许任何时延合法的候选组合 | 指标计算、单对象目标与决胜 |
| capacity | 容量取见证值加松弛，时间允许任何合法组合 | 单独检验容量分配 |
| coupled | 空间与时间存在总体取舍，同时加入独立扰动；两预算取见证值加松弛 | 双预算优化 |
| balanced | 所有候选数值满足 `最终大小+压缩时间=原始大小` | 精确资源平衡，攻击可行性修复 |
| stages | 在coupled基础上，给两阶段候选额外空间收益和时间开销 | 两阶段取舍与顺序差异 |
| ties | 零目标权重、精确平衡、部分相同指标不同编号的候选 | 完整决胜规则 |
| boundary | 精确平衡、大频率/优先级/恢复权重，时延恰好达限或超限1ns | 宽整数与硬边界 |
| extreme | 两种极端、随机中档、随机中档见证定双预算，至少4候选 | 紧预算全局分配与极端诱导 |
| extreme-hard | 窄扰动或精确平衡中档、极快方案平衡、逐对象随机候选编号 | 满规模紧双预算专项压力 |

auto按组选择：A independent、B capacity、C coupled、D stages、E coupled、F boundary。

balanced默认零松弛。设对象原始大小为L，候选压缩时间为a，最终大小为L-a。选一组合法见证，令时间预算为见证的a之和，容量为原始大小总和减去该时间预算。任何可行解都必须精确达到两个预算，空间修复与时间修复直接冲突。

coupled、stages使用见证设置预算，保证有解；不能保证两个约束对所有种子都同时起作用。independent完全放宽两预算，capacity完全放宽时间，所以这两种模式中slack不会按相同比例影响所有预算。

数据是人工对抗数值，并非真实压缩实验。高强度是一组针对性结构，不意味着每个规模、种子都必然难住所有算法。建议同时测balanced与coupled/stages，不要用单个零松弛数据代表全部优化质量。

## 独立校验

```powershell
# 流式读取，适用于十万对象；逐阶段独立重算，用BigInt验证见证及元数据
node tools/validate_gen.mjs data/generated/hard.in

# 也可校验求解器自己的输出；此时不要求其统计等于植入见证
node tools/validate_gen.mjs data/generated/hard.in your-solver.out

# 48组小规模配置、96个用例；另检查4档扰动及非法参数
node tools/check_gen.mjs
```

生成器先写临时正文，再写输入头与正文，因此不会把百万候选全部保存在内存中。临时文件在正常完成或异常退出时清理；强制杀进程可能留下 `.gen-*.tmp`。规模越大，磁盘读写成本越明显。

随附 `generated/suite/` 是已生成的20份示例，`validation.json` 保存独立校验结果；它们按文件数量匹配截图比例，不等于官方评测分值。
