# 代码框架、编译与提交

建议GNU C++17，Python工具要求Python≥3.10、无需第三方包。Makefile面向Linux/macOS shell环境；也可直接执行下列编译命令。

```bash
make
# 或手工编译：
g++ -std=c++17 -O2 -Wall -Wextra -Iinclude src/main.cpp src/strategy.cpp -o solution
```

框架中的src/main.cpp负责读取完整逐阶段输入、调用优化函数、按要求输出。include/strategy.hpp声明数据结构，include/metrics.hpp汇总阶段并用128位计算代价。选手主要修改src/strategy.cpp中的OptimizeCompressionStrategy。

函数接收objects、容量、压缩时间预算及ObjectiveWeights。decisions必须与对象输入顺序一致；totalStoredBytes和totalCompressTimeNs也应与decisions一致。文件评测只输出决策，判题器独立重算统计。

本仓库的src/strategy.cpp已接入hybrid：用fallback组合及其安全替代者建立可行起点，再运行资源价格、大范围重选和局部改进。其共用源码位于../algorithms/baseline_hybrid.cpp，单文件生成器会展开该源码。函数接口、保底处理和时间预算见本包README。tools/baseline_v1_1.cpp仍是独立可运行的三轮逐对象改进基线，可用作初步对照；其--search为额外启发式，不是最优解算法。

```bash
./bin/solution < samples/sample.in > candidate.out
python3 tools/checker.py samples/sample.in candidate.out
./bin/baseline < tests/optimization/P01_24.in > candidate.out
python3 tools/checker.py tests/optimization/P01_24.in candidate.out --metadata tests/optimization/P01_24.json
```

本地批量检查：

```bash
python3 tools/check_suite.py ./bin/solution --suite all --report starter_report.json
python3 tools/check_suite.py ./bin/baseline --suite optimization --report baseline_report.json
```

本地runner默认每文件10秒，可用--timeout修改；这只是便于调试，不替代比赛沙箱，不限制内存、不保证捕获所有运行违规。大型Python检查可能需要2 GiB以上主机内存，不能据此判断C++参赛程序超过512 MiB。

若平台要求提交单个源文件：

```bash
make submission
g++ -std=c++17 -O2 submission.cpp -o submission
./submission < samples/sample.in
```

make submission把当前头文件、strategy.cpp和main.cpp合并为submission.cpp。每次修改模块后需重新生成；不要同时编辑生成文件与模块。提交源文件或可执行程序、命名及编译器版本以主办方公告为准。

建议自行验证Q>1、NONE、恢复超限、非连续ID、零耗时和128位大整数。日志使用stderr，stdout只能包含规定决策。随机算法固定种子。
