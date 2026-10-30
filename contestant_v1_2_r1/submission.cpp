// 自动生成：请修改算法或接口源码后运行 tools/make_submission.py。
// hybrid SHA256 (UTF-8, LF): 65c2a83da0b60e27e4a9c233e270cd032c1b24212d9a5d9c622926f82f6bc788

// ---- include/strategy.hpp ----
#include <cstdint>
#include <vector>

enum class AlgorithmType { NONE=0, ALGORITHM_A=1, ALGORITHM_B=2, ALGORITHM_C=3 };
enum class DataType { GENERIC_DATA=0, MODEL_DATA=1, IMAGE_DATA=2,
                      TEXT_LOG_DATA=3, CACHE_DATA=4, STRUCTURED_DATA=5 };
struct CompressionStage {
    AlgorithmType algorithm;
    std::int64_t inputBytes, outputBytes, compressTimeNs, decompressTimeNs;
};
struct CompressionOption { int optionId; std::vector<CompressionStage> stages; };
struct DataObject {
    int objectId;
    DataType dataType;
    std::int64_t originalBytes, accessFrequency;
    int priority;
    std::int64_t maxRestoreLatencyNs;
    std::vector<CompressionOption> options;
    int fallbackOptionId;  // v1.1: all designated options together are feasible
};
struct ObjectiveWeights { std::int64_t restore, compress, storage; };
struct CompressionDecision { int objectId, selectedOptionId; };
struct OptimizationResult {
    std::vector<CompressionDecision> decisions;
    std::int64_t totalStoredBytes=0, totalCompressTimeNs=0;
};
OptimizationResult OptimizeCompressionStrategy(
    const std::vector<DataObject>& objects,
    std::int64_t storageCapacityBytes,
    std::int64_t compressTimeBudgetNs,
    const ObjectiveWeights& weights);

// ---- include/metrics.hpp ----
using Cost = __int128_t;
struct OptionMetrics {
    std::int64_t storedBytes, compressNs, restoreNs;
    Cost cost;
};
inline OptionMetrics GetMetrics(const DataObject& object,
                                const CompressionOption& option,
                                const ObjectiveWeights& weights) {
    OptionMetrics m{object.originalBytes, 0, 0, 0};
    for (const auto& stage : option.stages) {
        m.storedBytes = stage.outputBytes;
        m.compressNs += stage.compressTimeNs;
        m.restoreNs += stage.decompressTimeNs;
    }
    m.cost = Cost(weights.restore) * object.priority * object.accessFrequency * m.restoreNs
           + Cost(weights.compress) * m.compressNs
           + Cost(weights.storage) * m.storedBytes;
    return m;
}

// ---- src/strategy.cpp ----

// 共用当前 hybrid 实现，避免维护两份搜索代码。
// 此宏关闭独立程序的读入器和 main，只引入算法及其数据结构。
#define HYBRID_LIBRARY
#include <bits/stdc++.h>
using namespace std;

using ll = long long;
using i128 = __int128_t;
using ld = long double;

// 百万候选会产生数百万个整数。批量读入，避免逐个调用格式化输入。
#ifndef HYBRID_LIBRARY
struct FastInput {
    static constexpr int size = 1 << 16;
    char buf[size];
    int pos = 0, len = 0;
    bool good = true;
    // 取出一个字节；缓冲区用完才调用 fread，避免每个字符一次系统读入。
    // 返回 unsigned char 转成的非负整数，文件结束返回 EOF，二者不会混淆。
    // 这个函数只移动读指针，是否把 EOF 视为读入失败由整数读取函数决定。
    int get() {
        if (pos == len) { len = fread(buf, 1, size, stdin); pos = 0; }
        return pos < len ? (unsigned char)buf[pos++] : EOF;
    }
    // 跳过空白并读取一个十进制整数，写入 x；返回自身以支持连续 >>。
    // T 可以是普通整数或 i128。若开始读取前已经到 EOF，则令 x=0 并将 good 置为 false。
    // 这是面向题目规范输入的快速解析器，不负责完整校验输入格式和取值范围。
    template<class T> FastInput& operator>>(T& x) {
        int c;
        do { c = get(); } while (c != EOF && c <= ' ');
        if (c == EOF) { x = 0; good = false; return *this; }
        bool neg = c == '-';
        if (neg) c = get();
        unsigned long long v = 0;
        while (c >= '0' && c <= '9') { v = v * 10 + c - '0'; c = get(); }
        x = neg ? (T)(-v) : (T)v;
        return *this;
    }
    // 供 if(input) 或 if(!(input >> x)) 检查读取状态。
    // good 只表示是否曾在开始读整数时遇到 EOF，不等价于候选是否合法。
    explicit operator bool() const { return good; }
} input;
#endif

// 资源下界剪枝 + 折半 / 模筛选搜索 + 价格差值指导的大范围重选。
// 编译：g++ -std=c++17 -O2 baseline_hybrid.cpp -o baseline_hybrid.exe
// --stats 输出搜索统计；--beam-ms 400 设置近似 DP 软预算，0 表示关闭。
// 默认每例从读入前计时，1800ms 停止搜索，给输出等留余量；--search-ms 0 取消时限。
// --no-pair / --no-simple-cuts / --no-schedule 可做消融；--low-hash 为可选实验。
// 第 14 版：在第 13 版上增加允许成员重叠的混合方案批量交换。
// fallback 是可行上界，只有完整可行且按真实目标更优的组合才能更新答案。
struct Option {
    ll id;
    i128 s = 0, t = 0, d = 0, cost = 0;
    // 这里只控制启发式排序，用 double 减小候选体积并加快反复扫描。
    // 实际资源、代价及最终决胜仍使用 i128。
    double value = 0, space = 0, time = 0;
};

struct Object {
    ll id;
    vector<Option> opt;
};

struct Solution {
    vector<int> x; // 第 i 个对象选择的候选下标，不是 optionId
    i128 s = 0, t = 0, d = 0, cost = 0;
};

struct Solver {
    using Clock = chrono::steady_clock;
    Clock::time_point begin=Clock::now(),deadline=Clock::time_point::max();
    bool smallComplete = false;
    long long smallNodes = 0;
    int coreTried = 0, coreHits = 0;
    long long sampleQueries = 0;
    long long streamPairs = 0;
    bool streamComplete = false; // 只表示全量可行性检查结束，不表示目标最优。
    int boundRemoved = 0;
    int residueRemoved = 0;
    i128 lowerSpace=0,lowerTime=0; // 任意可行解的资源总量下界，由整数必要条件推出。
    long long modPairs=0;
    int modRounds=0,modHits=0;
    bool useMod=true,useRegret=true; // 可关闭两项实验，便于在相同输入上作消融比较。
    ld guideS=0,guideT=0,costScale=1;
    vector<tuple<ld,ld,ld>> priceGuides; // 下界较强的几组归一化价格。
    long long boundedNodes=0;
    int boundedCacheHits=0,priceCacheHits=0;
    bool useExtraSearch=true;
    bool useBulkExchange=true;
    int bulkCalls=0,bulkHits=0,bulkTypes=0;
    long long bulkObjects=0;
    double bulkMs=0;
    int extraRounds=0,extraHits=0;
    double extraMs=0;
    set<vector<i128>> completedBoundedCores; // 精确键；只保存完整搜索后的状态。
    i128 costBase=0;
    int searchLimit = 1800; // 包括本例读入；0 表示只限制工作量。
    int priceRounds=0;
    int n;
    i128 capacity, budget;
    ld spaceScale, timeScale;
    vector<Object> obj;
    vector<Option> initial; // 可选的逐对象保底候选；为空时兼容不带 fallback 的输入。
    // 价格扫描只读三个浮点数，连续存放，避免每轮跨过整块宽整数候选。
    struct Price { double value,space,time; };
    vector<Price> prices;
    Solution best;
    bool found = false;
    vector<Solution> near; // 最接近可行的三个不同组合
    int beamLimit = 400, beamTried = 0, beamDone = 0, beamHit = 0, beamRepair = 0;
    int beamGroup = 0; // 完整处理过的最大组大小
    int beamProgress = 0; // 降低了超限程度，但尚未完全可行的次数
    array<int, 3> stageCalls{};
    double beamMs = 0;
    double firstMs = -1, polishMs = 0;
    int polishRounds = 0, polishHits = 0, extendedTried = 0;
    Clock::time_point polishDeadline=Clock::time_point::max();
    bool usePriceCut=true,useShortlist=true;
    int priceRemoved=0,priceFixed=0,shortTried=0,shortHits=0;
    double priceCutMs=0,shortMs=0;
    ll tightS=0,tightT=0; // 联合资源变化中，预算相对最紧的方向。
    // 新种子比较后保留前三项；哈希与较小候选集有覆盖取舍，不默认开启。
    bool usePair=true,useSimpleCuts=true,useSchedule=true,useLowHash=false,useSmallShortlist=false;
    long long pairChecks=0;
    int pairHits=0,simpleCuts=0,modCursor=0,modResumes=0;
    double pairMs=0;
    bool useIncumbent=true;
    int chainTried=0,chainHits=0;
    double chainMs=0;
    vector<uint64_t> modKey; // 范围和候选的精确记录，续搜不依赖哈希碰撞概率。
    bool modPending=false; // 未完成的余数批次可以在其他方法试过后继续。

    // 目标相同后，依次比较空间、压缩时间、解压时间、方案编号。
    // 比较同一对象的两个候选，返回 a 是否按题目完整决胜顺序严格更优。
    // 顺序为 cost、s、t、d、原始方案编号；完全相同返回 false。
    // 这里只比较目标，不检查双预算，也不能单独用它判断资源支配。
    static bool lessOption(const Option& a, const Option& b) {
        return tie(a.cost, a.s, a.t, a.d, a.id)
             < tie(b.cost, b.s, b.t, b.d, b.id);
    }

    // 比较两份完整组合，先比较四项总量，再按对象输入顺序比较真实方案编号。
    // a.x/b.x 必须是当前 obj 中的有效候选下标，不能拿删项前的下标调用。
    // 不检查可行性，既用于可行解比较，也用于超限程度相同的起点决胜；耗时最坏 O(N)。
    bool better(const Solution& a, const Solution& b) const {
        auto ka = tie(a.cost, a.s, a.t, a.d);
        auto kb = tie(b.cost, b.s, b.t, b.d);
        if (ka != kb) return ka < kb;
        for (int i = 0; i < n; ++i) {
            ll x = obj[i].opt[a.x[i]].id, y = obj[i].opt[b.x[i]].id;
            if (x != y) return x < y;
        }
        return false;
    }

    // 用精确整数检查总空间、总压缩时间是否均未超预算，耗时 O(1)。
    // 前提是 a 的汇总量来自合法候选；这里不重新扫描选择，也不再次检查单对象恢复时延。
    bool feasible(const Solution& a) const {
        return a.s <= capacity && a.t <= budget;
    }

    // V 只负责搜索方向；真正的预算检查始终用整数。
    // 计算归一化超限指标 V：空间正超限/空间尺度 + 时间正超限/时间尺度。
    // 尺度在 read 中设为 max(1,预算)，避免零预算除零；满足的资源项贡献为零。
    // 只用于比较修复方向，浮点结果不能替代 feasible 的整数判定。
    ld violation(i128 s, i128 t) const {
        return (ld)max((i128)0, s - capacity) / spaceScale
             + (ld)max((i128)0, t - budget) / timeScale;
    }

    // 根据完整选择 x 从头汇总 s/t/d/cost，并把选择复制进返回值，耗时 O(N)。
    // x[i] 是候选数组下标；函数不替调用者检查下标或预算。
    // 恢复枚举结果及最终输出前使用它，避免增量维护或状态编码出错后直接输出。
    Solution evaluate(const vector<int>& x) const {
        Solution a;
        a.x = x;
        for (int i = 0; i < n; ++i) {
            const auto& o = obj[i].opt[x[i]];
            a.s += o.s; a.t += o.t; a.d += o.d; a.cost += o.cost;
        }
        return a;
    }

    // 将组合 a 中第 i 个对象改选候选 j，按新旧差值 O(1) 更新四项总量。
    // 同时更新 a.x[i]，但不判断替换是否可行、是否改善，也不更新全局 best。
    // 调用者必须先计算接受条件，并确保 a 原来的汇总值与当前选择一致。
    void replace(Solution& a, int i, int j) const {
        const auto& old = obj[i].opt[a.x[i]];
        const auto& now = obj[i].opt[j];
        a.s += now.s - old.s;
        a.t += now.t - old.t;
        a.d += now.d - old.d;
        a.cost += now.cost - old.cost;
        a.x[i] = j;
    }

    // 统一登记完整组合：可行时维护全局 best/found，并记录首次可行时间。
    // 不可行时，去重后只保留 V 最小的三个 near 起点，供后续修复使用。
    // 可能复制选择向量，但不会修改传入的 a，也不会把不可行组合登记为答案。
    void save(const Solution& a) {
        if (feasible(a)) {
            if(!found)firstMs=chrono::duration<double,milli>(Clock::now()-begin).count();
            if (!found || better(a, best)) best = a;
            found = true;
            return;
        }
        for (const auto& b : near) if (a.x == b.x) return;
        // near 的排序规则：先比较浮点超限程度，V 相同时再按完整目标顺序决胜。
        auto closer = [&](const Solution& x, const Solution& y) {
            ld vx = violation(x.s, x.t), vy = violation(y.s, y.t);
            return vx != vy ? vx < vy : better(x, y);
        };
        // 先比较再复制，避免每轮都复制一整条答案。
        if (near.size() == 3 && !closer(a, near.back())) return;
        near.push_back(a);
        sort(near.begin(), near.end(), closer);
        if (near.size() > 3) near.pop_back();
    }

    // mode：0 为价格选择，1/2/3 分别为最小代价/空间/时间起点。
    // 逐对象独立选择并返回完整汇总组合，耗时 O(M)，不负责满足总预算或保存结果。
    // mode=0 使用归一化价格分数；1、2、3 分别取最小代价、最小空间、最小时间。
    // 价格模式要求 prices 已按当前候选顺序连续建立；ls/lt 是归一化坐标中的价格。
    // 非价格模式同值时也调用 lessOption，保证起点的决胜顺序一致。
    Solution choose(int mode, ld ls = 0, ld lt = 0) const {
        vector<int> x(n, 0);
        double ps = (double)ls, pt = (double)lt;
        const Price* price=prices.data();
        for (int i = 0; i < n; ++i) {
            const auto& opt = obj[i].opt;
            // 价格模式只读取连续缓存里的三个浮点数；真实目标值最后由 evaluate 汇总。
            auto score = [&](const Price& o) {
                return o.value + ps * o.space + pt * o.time;
            };
            // 保存当前最优分数，价格搜索中每个候选只计算一次。
            if (mode == 0) {
                double lowest = score(price[0]);
                for (int j = 1; j < (int)opt.size(); ++j) {
                    double v = score(price[j]);
                    if (v < lowest || (v == lowest && lessOption(opt[j], opt[x[i]]))) {
                        lowest = v;
                        x[i] = j;
                    }
                }
                price+=opt.size();continue;
            }
            for (int j = 1; j < (int)opt.size(); ++j) {
                const auto& a = opt[j];
                const auto& b = opt[x[i]];
                bool take;
                if (mode == 1) take = lessOption(a, b);
                else if (mode == 2)
                    take = a.s != b.s ? a.s < b.s : lessOption(a, b);
                else
                    take = a.t != b.t ? a.t < b.t : lessOption(a, b);
                if (take) x[i] = j;
            }
        }
        return evaluate(x);
    }

    // 对坐标价格做指数括界和二分，跨过固定步长难以到达的离散切换点。
    // 价格只生成全局候选与启发式方向，所有答案仍由整数可行性和完整目标决定。
    void refinePrices(Clock::time_point end) {
        if(prices.empty() || Clock::now()>=end)return;
        int calls=0,limit=max(24,min(96,(int)(12000000/max((size_t)1,prices.size()))));
        ld ls=guideS,lt=guideT,top=-numeric_limits<ld>::infinity();
        for(auto [bound,s,t]:priceGuides)top=max(top,bound);
        auto probe=[&](ld ps,ld pt,Solution& a){
            if(calls>=limit || Clock::now()>=end)return false;
            ++calls;++priceRounds;a=choose(0,ps,pt);save(a);
            ld bound=(ld)(a.cost-costBase)/costScale
                +ps*(ld)(a.s-capacity)/spaceScale+pt*(ld)(a.t-budget)/timeScale;
            if(isfinite(bound)){
                if(bound>top){top=bound;guideS=ps;guideT=pt;}
                bool duplicate=false;
                for(auto [v,s,t]:priceGuides)if(s==ps && t==pt)duplicate=true;
                if(!duplicate){
                    priceGuides.emplace_back(bound,ps,pt);
                    sort(priceGuides.begin(),priceGuides.end(),greater<tuple<ld,ld,ld>>());
                    if(priceGuides.size()>4)priceGuides.resize(4);
                }
            }
            return true;
        };
        for(int pass=0;pass<3;++pass){
            for(int axis=0;axis<2;++axis){
                auto value=[&](const Solution& a){return axis==0?a.s:a.t;};
                i128 cap=axis==0?capacity:budget;
                ld old=axis==0?ls:lt;
                auto at=[&](ld x,Solution& a){return probe(axis==0?x:ls,axis==1?x:lt,a);};
                Solution a;
                if(!at(0,a))return;
                if(value(a)<=cap){(axis==0?ls:lt)=0;continue;}
                ld low=0,high=max(1.0L,old);bool bracket=false;
                for(int step=0;step<48;++step){
                    if(!at(high,a))return;
                    if(value(a)<=cap){bracket=true;break;}
                    low=high;high*=2;
                    if(!isfinite(high))break;
                }
                if(!bracket)continue;
                for(int step=0;step<16;++step){
                    ld mid=low+(high-low)/2;
                    if(mid==low || mid==high)break;
                    if(!at(mid,a))return;
                    if(value(a)<=cap)high=mid;else low=mid;
                }
                (axis==0?ls:lt)=high;
            }
        }
    }

    // 原地修复一个可能超限的组合，最多按对象顺序扫描四遍。
    // 每次只接受 V 严格下降的单对象替换，允许一种资源增加以换取另一种资源减少。
    // 达到可行、整遍无变化或整例截止时停止；返回后的 a 仍可能不可行。
    // 此函数不调用 save，外层应在检查 feasible 后登记结果。
    void repairFeasibility(Solution& a) const {
        for (int pass = 0; pass < 4 && !feasible(a); ++pass) {
            bool changed = false;
            for (int i = 0; i < n; ++i) {
                if((i&255)==0 && Clock::now()>=deadline)return;
                const auto& opt = obj[i].opt;
                int old = a.x[i], pick = old;
                ld current = violation(a.s, a.t), lowest = current;
                for (int j = 0; j < (int)opt.size(); ++j) {
                    ld v = violation(a.s + opt[j].s - opt[old].s,
                                     a.t + opt[j].t - opt[old].t);
                    if (v < lowest || (v == lowest && v < current
                                      && lessOption(opt[j], opt[pick]))) {
                        lowest = v;
                        pick = j;
                    }
                }
                if (pick != old) {
                    replace(a, i, pick);
                    changed = true;
                    if (feasible(a)) return;
                }
            }
            if (!changed) break;
        }
    }

    void repairCost(Solution& a,Clock::time_point end) const {
        struct Move {ld ratio,gain;i128 loss;int i,j;};
        for(int pass=0;pass<3 && !feasible(a) && Clock::now()<end;++pass){
            vector<Move> moves;moves.reserve(n);
            i128 ds=max((i128)0,a.s-capacity),dt=max((i128)0,a.t-budget);
            for(int i=0;i<n;++i){
                if((i&511)==0 && Clock::now()>=end)return;
                const auto& old=obj[i].opt[a.x[i]];
                Move bestMove{numeric_limits<ld>::infinity(),0,0,i,-1};
                for(int j=0;j<(int)obj[i].opt.size();++j){
                    const auto& o=obj[i].opt[j];
                    i128 ns=max((i128)0,a.s+o.s-old.s-capacity);
                    i128 nt=max((i128)0,a.t+o.t-old.t-budget);
                    ld gain=(ld)(ds-ns)/spaceScale+(ld)(dt-nt)/timeScale;
                    if(gain<=0)continue;
                    i128 loss=o.cost-old.cost;ld ratio=(ld)loss/gain;
                    if(ratio<bestMove.ratio || (ratio==bestMove.ratio && gain>bestMove.gain))
                        bestMove={ratio,gain,loss,i,j};
                }
                if(bestMove.j>=0)moves.push_back(bestMove);
            }
            sort(moves.begin(),moves.end(),[](const Move& a,const Move& b){
                return tie(a.ratio,a.loss,a.i)<tie(b.ratio,b.loss,b.i);
            });
            bool changed=false;
            for(const auto& move:moves){
                if(Clock::now()>=end)return;
                const auto& old=obj[move.i].opt[a.x[move.i]];
                const auto& o=obj[move.i].opt[move.j];
                i128 ns=max((i128)0,a.s+o.s-old.s-capacity),nt=max((i128)0,a.t+o.t-old.t-budget);
                i128 cs=max((i128)0,a.s-capacity),ct=max((i128)0,a.t-budget);
                if((ld)(cs-ns)/spaceScale+(ld)(ct-nt)/timeScale<=0)continue;
                replace(a,move.i,move.j);changed=true;
                if(feasible(a))return;
            }
            if(!changed)break;
        }
    }

    // 原修复与成本修复从同一起点出发，完成后按真实目标选优。
    // 有可行解不代表损失/资源比贪心可靠，不能直接丢掉第 9 版的修复结果。
    void repair(Solution& a) const {
        if(!found){repairFeasibility(a);return;}
        Solution alternate=a;
        repairFeasibility(a);
        if(feasible(a))improve(a);
        repairCost(alternate,min(deadline,Clock::now()+chrono::milliseconds(80)));
        if(feasible(alternate)){
            improve(alternate);
            if(!feasible(a) || better(alternate,a))a=move(alternate);
        }
    }

    // 对已有可行组合做最多两遍单点改进，原地更新 a。
    // 每次替换都保持两个预算成立，并按 lessOption 改善代价或同代价决胜项。
    // 遇到整例截止提前返回；不枚举多点交换，也不单独更新全局 found 标记。
    void improve(Solution& a) const {
        for (int pass = 0; pass < 2; ++pass) {
            bool changed = false;
            for (int i = 0; i < n; ++i) {
                if((i&255)==0 && Clock::now()>=deadline)return;
                const auto& opt = obj[i].opt;
                int old = a.x[i], pick = old;
                for (int j = 0; j < (int)opt.size(); ++j) {
                    if (a.s + opt[j].s - opt[old].s > capacity) continue;
                    if (a.t + opt[j].t - opt[old].t > budget) continue;
                    if (lessOption(opt[j], opt[pick])) pick = j;
                }
                if (pick != old) {
                    replace(a, i, pick);
                    changed = true;
                }
            }
            if (!changed) break;
        }
    }

    struct Node { int prev, choice; }; // 只记录保留状态的父节点，避免复制千个选择
    struct State {
        i128 s = 0, t = 0, d = 0, cost = 0;
        int path = -1, rank = 0, choice = 0;
        bool base = false; // 当前完整选择对应的前缀，可行或不可行都保留
        ld v = 0; // 用当前选择补齐剩余对象时，整个组合的超限程度
    };

    // 固定组外选择，联合重选 group 中的对象。成功前不修改 start。
    // 修复允许分批降低 V，不要求这一组对象独自消除全部超限。
    // 优化时保持可行；超时或没有改善时，start 不变。
    // 联合重选 group 中的对象，组外沿用 start；group 传值后按输入位置排序。
    // end 是绝对截止时间，width 是每层保留状态的目标上限，内部限制为 32～4096。
    // start 可行时只接受保持可行的完整目标改进；不可行时可接受分批降低 V 的结果。
    // 返回 true 仅表示本次 DP 完成，不保证修改了 start；false 也不表示原问题无解。
    // 组内分桶会丢状态，因此这是启发式。结果由真实候选重算，调用者负责 save。
    bool beam(Solution& start, vector<int> group, Clock::time_point end, int width = 256) {
        ++beamTried;
        sort(group.begin(), group.end()); // 编号决胜按对象输入顺序比较
        int k = (int)group.size();
        if (!k) return false;
        bool keepBase = feasible(start);
        ld oldV = violation(start.s, start.t);
        i128 c = capacity - start.s, b = budget - start.t, oldCost = 0;
        for (int i : group) {
            const auto& o = obj[i].opt[start.x[i]];
            c += o.s; b += o.t; oldCost += o.cost;
        }
        // c/b 为负，表示组外占用已超限；修复仍可减少组内占用，不能直接退出。
        i128 outsideS = capacity - c, outsideT = budget - b;
        vector<i128> minS(k + 1), minT(k + 1), minCost(k + 1);
        vector<i128> baseS(k + 1), baseT(k + 1);
        for (int p = k - 1; p >= 0; --p) {
            const auto& opt = obj[group[p]].opt;
            i128 s = opt[0].s, t = opt[0].t, cost = opt[0].cost;
            for (const auto& o : opt) {
                s = min(s, o.s); t = min(t, o.t); cost = min(cost, o.cost);
            }
            minS[p] = minS[p + 1] + s;
            minT[p] = minT[p + 1] + t;
            minCost[p] = minCost[p + 1] + cost;
            const auto& old = opt[start.x[group[p]]];
            baseS[p] = baseS[p + 1] + old.s;
            baseT[p] = baseT[p + 1] + old.t;
        }
        if (keepBase && (minS[0] > c || minT[0] > b)) return false;

        width = max(32, min(4096, width));
        int extra = min(16, max(1, width / 16));
        int grid = max(1, (int)sqrt(width - 1 - 3 * extra));
        vector<Node> path;
        path.reserve((size_t)k * width);
        vector<State> dp(1);
        dp[0].base = true;
        for (int p = 0; p < k; ++p) {
            if (Clock::now() >= end) return false;
            const auto& opt = obj[group[p]].opt;
            vector<State> next;
            next.reserve(dp.size() * opt.size());
            for (const auto& a : dp) {
                for (int j = 0; j < (int)opt.size(); ++j) {
                    State z = a;
                    z.s += opt[j].s; z.t += opt[j].t;
                    z.d += opt[j].d; z.cost += opt[j].cost;
                    z.choice = j;
                    z.base = a.base && j == start.x[group[p]];
                    if (keepBase) {
                        if (z.s + minS[p + 1] > c || z.t + minT[p + 1] > b) continue;
                        if (z.cost + minCost[p + 1] > oldCost) continue;
                    } else {
                        // 剩余最小资源给出 V 的乐观下界，只排除连当前 V 都达不到的状态。
                        ld lowerV = violation(outsideS + z.s + minS[p + 1],
                                              outsideT + z.t + minT[p + 1]);
                        if (!z.base && lowerV > oldV) continue;
                        // 排序用“剩余对象保持当前选择”的完整组合估计，而非只看前缀。
                        z.v = violation(outsideS + z.s + baseS[p + 1],
                                        outsideT + z.t + baseT[p + 1]);
                    }
                    next.push_back(z);
                }
            }
            if (next.empty()) return false;
            // 此时 rank 是父前缀的字典序排名，加上当前 optionId 即可决胜。
            // 比较 next 中两个前缀：修复时先看用当前选择补齐后的整份 V，再看真实目标。
            // rank 是父前缀的字典序排名，与本层 optionId 合起来即可比较编号序列。
            auto betterNext = [&](int x, int y) {
                const auto& a = next[x]; const auto& z = next[y];
                if (!keepBase && a.v != z.v) return a.v < z.v;
                return make_tuple(a.cost, a.s, a.t, a.d, a.rank, opt[a.choice].id)
                     < make_tuple(z.cost, z.s, z.t, z.d, z.rank, opt[z.choice].id);
            };
            vector<int> selected;
            if ((int)next.size() <= width) {
                selected.resize(next.size());
                iota(selected.begin(), selected.end(), 0);
            } else {
                vector<char> used(next.size());
                // 将 next[i] 放进本层保留集合；格子、极端状态和保底前缀可能重复，需统一去重。
                auto add = [&](int i) {
                    if (!used[i]) { used[i] = true; selected.push_back(i); }
                };
                i128 loS = next[0].s, hiS = loS, loT = next[0].t, hiT = loT;
                for (int i = 0; i < (int)next.size(); ++i) {
                    loS = min(loS, next[i].s); hiS = max(hiS, next[i].s);
                    loT = min(loT, next[i].t); hiT = max(hiT, next[i].t);
                    if (next[i].base) add(i); // 强制保留当前完整选择的前缀
                }
                vector<int> cell(grid * grid, -1);
                for (int i = 0; i < (int)next.size(); ++i) {
                    int x = (int)((next[i].s - loS) * grid / (hiS - loS + 1));
                    int y = (int)((next[i].t - loT) * grid / (hiT - loT + 1));
                    int& pick = cell[x * grid + y];
                    if (pick < 0 || betterNext(i, pick)) pick = i;
                }
                for (int i : cell) if (i >= 0) add(i);
                // 格子代表 + 三类极端状态 + 一个保底，总数不超过 width。
                vector<int> order(next.size());
                iota(order.begin(), order.end(), 0);
                for (int mode = 0; mode < 3; ++mode) {
                    // mode=0 取综合排名，mode=1/2 优先取最省空间/时间的极端状态，保留资源多样性。
                    auto cmp = [&](int x, int y) {
                        if (mode == 1 && next[x].s != next[y].s) return next[x].s < next[y].s;
                        if (mode == 2 && next[x].t != next[y].t) return next[x].t < next[y].t;
                        return betterNext(x, y);
                    };
                    int count = min(extra, (int)order.size());
                    partial_sort(order.begin(), order.begin() + count, order.end(), cmp);
                    for (int j = 0; j < count; ++j) add(order[j]);
                }
            }
            // 按前缀编号序列重新排名，下一层比较时只需两个整数。
            // 只按选择序列重新分配 rank，不改变状态的真实资源；下一层不必复制整条路径作决胜。
            sort(selected.begin(), selected.end(), [&](int x, int y) {
                return make_pair(next[x].rank, opt[next[x].choice].id)
                     < make_pair(next[y].rank, opt[next[y].choice].id);
            });
            dp.clear();
            for (int i : selected) {
                State z = next[i];
                z.rank = (int)dp.size();
                path.push_back({z.path, z.choice});
                z.path = (int)path.size() - 1;
                dp.push_back(z);
            }
        }
        if (Clock::now() >= end) return false;
        ++beamDone;
        beamGroup = max(beamGroup, k);
        int pick = 0;
        for (int i = 1; i < (int)dp.size(); ++i) {
            const auto& a = dp[i]; const auto& z = dp[pick];
            if (!keepBase && a.v != z.v) {
                if (a.v < z.v) pick = i;
            } else if (tie(a.cost, a.s, a.t, a.d, a.rank) < tie(z.cost, z.s, z.t, z.d, z.rank)) pick = i;
        }
        vector<int> x = start.x;
        int node = dp[pick].path;
        for (int p = k - 1; p >= 0; --p) {
            x[group[p]] = path[node].choice;
            node = path[node].prev;
        }
        Solution result = evaluate(x); // 从真实候选重算，分桶不改变任何资源数值
        bool accept = keepBase ? feasible(result) && better(result, start)
                               : feasible(result) || violation(result.s, result.t) < oldV;
        if (accept) {
            ++beamHit;
            if (!keepBase) {
                if (feasible(result)) ++beamRepair;
                else ++beamProgress;
            }
            start = move(result);
        }
        return true;
    }

    struct Candidate {
        ld score = 0;
        int id = -1, choice = 0;
    };
    using Pools = array<vector<Candidate>, 4>;

    // 每个阶段评分一次。对象不是仅按“能省多少”排名，还要计入实际超限、
    // 代价增加及对另一种紧张资源的需求。choice 只作为选组提示，不限制 DP。
    // 为组合 a 建立四类选组评分池：直接收益、释放空间、释放时间、价格不确定性。
    // scope 为空时扫描全部对象，否则只重评其中的对象下标；不修改 a 或候选。
    // limit 用于控制每类池保留规模，不表示最终必须选入多少对象。
    // Candidate.id 是对象数组下标，choice 只是预测资源需求的提示，后续搜索仍枚举全部候选。
    Pools buildPools(const Solution& a, int limit, const vector<int>* scope = nullptr) const {
        Pools pool;
        bool repairing = !feasible(a);
        ld oldV = violation(a.s, a.t);
        ld costUnit = max(1.0L, (ld)a.cost / max(1, n));
        ld unit = 1.0L / max(1, n);
        ld slackS = (ld)max((i128)0, capacity - a.s) / spaceScale;
        ld slackT = (ld)max((i128)0, budget - a.t) / timeScale;
        array<Candidate,3> extreme;
        ld releasedS=0,releasedT=0;
        ld priceS=guideS*costScale/spaceScale,priceT=guideT*costScale/timeScale;
        int countObjects = scope ? (int)scope->size() : n;
        for (int pos = 0; pos < countObjects; ++pos) {
            int i = scope ? (*scope)[pos] : pos;
            if (obj[i].opt.size() < 2) continue;
            const auto& old = obj[i].opt[a.x[i]];
            array<Candidate, 3> bestMove;
            for (int k = 0; k < (int)obj[i].opt.size(); ++k) {
                const auto& o = obj[i].opt[k];
                ld ds = (ld)(o.s - old.s) / spaceScale;
                ld dt = (ld)(o.t - old.t) / timeScale;
                ld dc = (ld)(o.cost - old.cost);
                ld penalty = repairing ? max(0.0L, dc) / costUnit : 0;
                array<ld, 3> score{};
                if (repairing) {
                    ld gain = oldV - violation(a.s + o.s - old.s, a.t + o.t - old.t);
                    if (gain > 0) score[0] = gain / (1 + penalty);
                    if (ds < 0) score[1] = -ds / (1 + penalty + max(0.0L, dt - slackT) / unit);
                    if (dt < 0) score[2] = -dt / (1 + penalty + max(0.0L, ds - slackS) / unit);
                }
                if(!repairing){
                    // 配合者按真实增价/释放资源排序，不能用整份解的平均代价稀释损失。
                    if(ds<0)score[1]=(ld)(old.s-o.s)/max(1.0L,max(0.0L,dc)
                        +priceT*max(0.0L,(ld)(a.t+o.t-old.t-budget)));
                    if(dt<0)score[2]=(ld)(old.t-o.t)/max(1.0L,max(0.0L,dc)
                        +priceS*max(0.0L,(ld)(a.s+o.s-old.s-capacity)));
                    if(-ds>releasedS){releasedS=-ds;extreme[1]={score[1],i,k};}
                    if(-dt>releasedT){releasedT=-dt;extreme[2]={score[2],i,k};}
                }
                for (int j = 0; j < 3; ++j)
                    if (score[j] > bestMove[j].score) bestMove[j] = {score[j], i, k};
            }
            for (int j = 0; j < 3; ++j)
                if (bestMove[j].id >= 0) pool[j].push_back(bestMove[j]);
            if(useRegret){
                // 保留的价格下，前两项越接近，越值得把这个对象放进联合重选。
                // 差值仅影响选组，不能据此删除候选。
                ld first=numeric_limits<ld>::infinity(),second=first;
                int pick=0,alternate=0;
                for(int j=0;j<(int)obj[i].opt.size();++j){
                    const auto& o=obj[i].opt[j];
                    ld q=o.value+guideS*o.space+guideT*o.time;
                    if(q<first){second=first;alternate=pick;first=q;pick=j;}
                    else if(q<second){second=q;alternate=j;}
                }
                ld score=(pick!=a.x[i]?2.0L:1.0L)/(1+max(0.0L,second-first)/unit);
                pool[3].push_back({score,i,pick==a.x[i]?alternate:pick});
            }
        }
        if(!repairing){
            // 用便宜配合者估计资源补偿成本，目标按预计净收益排序；仅作选组，不作删项。
            ld cheapS=numeric_limits<ld>::infinity(),cheapT=cheapS;
            for(int type:{1,2})for(const auto& v:pool[type]){
                const auto& old=obj[v.id].opt[a.x[v.id]];const auto& o=obj[v.id].opt[v.choice];
                ld release=(ld)(type==1?old.s-o.s:old.t-o.t);
                if(release<=0)continue;
                ld loss=max(0.0L,(ld)(o.cost-old.cost));
                (type==1?cheapS:cheapT)=min(type==1?cheapS:cheapT,loss/release);
            }
            pool[0].clear();
            for(int pos=0;pos<countObjects;++pos){
                int i=scope?(*scope)[pos]:pos;const auto& old=obj[i].opt[a.x[i]];
                Candidate goal;goal.score=-numeric_limits<ld>::infinity();
                for(int j=0;j<(int)obj[i].opt.size();++j){
                    const auto& o=obj[i].opt[j];if(o.cost>=old.cost)continue;
                    ld gain=(ld)(old.cost-o.cost),loss=0;
                    i128 needS=max((i128)0,a.s+o.s-old.s-capacity);
                    i128 needT=max((i128)0,a.t+o.t-old.t-budget);
                    if(needS>0)loss+=isfinite(cheapS)?cheapS*(ld)needS:gain+1;
                    if(needT>0)loss+=isfinite(cheapT)?cheapT*(ld)needT:gain+1;
                    if(goal.id<0 || gain-loss>goal.score)goal={gain-loss,i,j};
                }
                if(goal.id>=0)pool[0].push_back(goal);
            }
        }
        // 评分越大越优先，同分按对象下标稳定决胜，供截取和排序共用。
        auto cmp = [](const Candidate& x, const Candidate& y) {
            return x.score != y.score ? x.score > y.score : x.id < y.id;
        };
        for (auto& v : pool) {
            int count = max(128, limit * 4);
            if ((int)v.size() > count) {
                nth_element(v.begin(), v.begin() + count, v.end(), cmp);
                v.resize(count);
            }
            sort(v.begin(), v.end(), cmp);
        }
        // 低单位损失不能挤掉全部大容量提供者；它们只是额外备选，由联合 DP 决定用不用。
        if(!repairing)for(int type:{1,2})if(extreme[type].id>=0){
            auto e=extreme[type];auto& v=pool[type];
            if(none_of(v.begin(),v.end(),[&](const Candidate& c){return c.id==e.id && c.choice==e.choice;}))
                v.push_back(e);
        }
        return pool;
    }

    // 从可调整对象 ids 中挑选至多 limit 个对象，返回对象下标列表，不直接改方案。
    // 先取目标对象，再按预计缺少的空间/时间加入配合者；奇数轮补充价格不确定对象。
    // round 改变排名起点和固定随机序列，减少重复选组；随机补充不超过实际组大小的 5%。
    // 返回组可能不足 limit，也未保证有序；枚举函数会按自身需要排序。
    vector<int> selectGroup(const Solution& a, const Pools& pool, const vector<int>& ids,
                            int limit, int round) const {
        if ((int)ids.size() <= limit) return ids;
        vector<int> group;
        vector<char> used(n);
        int randomCount = limit / 20; // 随机对象至多 5%，小组可以完全不随机
        int rankedLimit = limit - randomCount;
        i128 predictedS = a.s, predictedT = a.t;
        // 尝试加入一个尚未选中的对象。predict=true 时累加提示替换的资源差值，
        // 仅用于估计还需要哪些配合者，不会真正改变 a；重复或名额已满返回 false。
        auto add = [&](const Candidate& candidate, bool predict) {
            int i = candidate.id;
            if (used[i] || (int)group.size() >= rankedLimit) return false;
            used[i] = true;
            group.push_back(i);
            if (predict) {
                const auto& old = obj[i].opt[a.x[i]];
                const auto& now = obj[i].opt[candidate.choice];
                predictedS += now.s - old.s;
                predictedT += now.t - old.t;
            }
            return true;
        };
        // 从指定评分池按本轮轮转顺序取对象；重复项不占成功取出的名额。
        auto take = [&](int kind, int count, bool predict) {
            const auto& v = pool[kind];
            int taken = 0;
            for (int p = 0; p < (int)v.size() && taken < count; ++p) {
                int pos = (round * max(1, limit / 4) + p) % v.size();
                if (add(v[pos], predict)) ++taken;
            }
        };
        // 先选真正有直接收益的目标；没有直接收益时，从更超限的资源方向切入。
        ld excessS = (ld)max((i128)0, a.s - capacity) / spaceScale;
        ld excessT = (ld)max((i128)0, a.t - budget) / timeScale;
        int primary = !pool[0].empty() ? 0 : (excessT > excessS ? 2 : 1);
        // 两种通用组装方式交替：净收益配额与按资源缺口寻找完整配合组。
        if(feasible(a) && primary==0 && round%2==1){
            // 按实际资源缺口组装收益者与提供者，不预设两者的数量比例。
            // 只影响选组；联合搜索仍保留组内全部候选，组外仍固定为当前解。
            const auto& targets=pool[0];
            auto planEnd=min(deadline,Clock::now()+chrono::milliseconds(5));
            for(int p=0;p<(int)targets.size() && (int)group.size()<rankedLimit;++p){
                if(Clock::now()>=planEnd)break;
                const auto& target=targets[(round*max(1,limit/4)+p)%targets.size()];
                if(used[target.id])continue;
                size_t before=group.size();i128 oldS=predictedS,oldT=predictedT;
                i128 deltaCost=0;
                auto plannedAdd=[&](const Candidate& c){
                    if(!add(c,true))return false;
                    deltaCost+=obj[c.id].opt[c.choice].cost-obj[c.id].opt[a.x[c.id]].cost;
                    return true;
                };
                plannedAdd(target);
                while((predictedS>capacity || predictedT>budget) && (int)group.size()<rankedLimit){
                    if(Clock::now()>=planEnd)break;
                    Candidate pick;ld top=0;
                    ld oldV=violation(predictedS,predictedT);
                    for(int kind=1;kind<=2;++kind)for(const auto& c:pool[kind]){
                        if(used[c.id])continue;
                        const auto& x=obj[c.id].opt[a.x[c.id]];const auto& y=obj[c.id].opt[c.choice];
                        ld gain=oldV-violation(predictedS+y.s-x.s,predictedT+y.t-x.t);
                        ld score=gain/(1+(ld)max((i128)0,y.cost-x.cost)/max(1.0L,(ld)a.cost/max(1,n)));
                        if(score>top){top=score;pick=c;}
                    }
                    if(pick.id<0)break;
                    plannedAdd(pick);
                }
                if(predictedS>capacity || predictedT>budget || deltaCost>=0){
                    while(group.size()>before){used[group.back()]=false;group.pop_back();}
                    predictedS=oldS;predictedT=oldT;
                }
            }
        }
        if(group.empty())take(primary, feasible(a)?max(1,limit/3):limit/2, true);

        // 一半轮次沿用资源收益选组，一半轮次给不确定对象留四分之一位置。
        // 保留互补资源和少量随机名额，避免所有轮次都围着同一批对象搜索。
        if(useRegret && round%2==1)take(3,limit/4,true);

        // 根据目标替换的资源差值，估计需要什么配合者，而不是固定 1:1 抽取。
        ld needS = (ld)max((i128)0, predictedS - capacity) / spaceScale;
        ld needT = (ld)max((i128)0, predictedT - budget) / timeScale;
        // 给每个实际缺少的资源留一个大容量备选，同时保留后面的便宜提供者。
        int volumeSlots=(rankedLimit-(int)group.size())/4;
        for(int type:{1,2})if(volumeSlots>0 && (type==1?needS:needT)>0 && !pool[type].empty()){
            auto best=pool[type].begin();
            auto release=[&](const Candidate& c){
                const auto& old=obj[c.id].opt[a.x[c.id]];const auto& o=obj[c.id].opt[c.choice];
                return type==1?old.s-o.s:old.t-o.t;
            };
            for(auto it=next(best);it!=pool[type].end();++it)if(release(*it)>release(*best))best=it;
            if(add(*best,false))--volumeSlots;
        }
        ld shareS = needS + needT > 0 ? needS / (needS + needT) : 0.5L;
        shareS = max(0.2L, min(0.8L, shareS)); // 仍给另一方向留一点配合空间
        int left = rankedLimit - (int)group.size();
        int spaceCount = (int)(left * shareS);
        take(1, spaceCount, false);
        take(2, left - spaceCount, false);
        // 重复对象或某类不足时，继续按排名补齐，不能把空位全部交给随机。
        for (int p = 0; (int)group.size() < rankedLimit; ++p) {
            bool any = false;
            for (int j = 0; j < 3; ++j) {
                if (p < (int)pool[j].size()) { add(pool[j][p], false); any = true; }
            }
            if (!any) break;
        }
        mt19937 rng(20261025 + round);
        randomCount = min(randomCount, (int)group.size() / 19); // 实际入组比例也不超过 5%
        int randomAdded = 0;
        for (int tries = 0; tries < randomCount * 100 && randomAdded < randomCount; ++tries) {
            int i = ids[rng() % ids.size()];
            if (!used[i]) { used[i] = true; group.push_back(i); ++randomAdded; }
        }
        return group;
    }

    // 管理分阶段近似搜索，在 beamLimit 与整例 deadline 的共同预算内运行。
    // 以 best 或 near 为起点，依次尝试最多 1000、160、16 个对象的联合重选。
    // 第一阶段全量评分，后续主要重评评分靠前及已尝试对象，避免反复扫描百万候选。
    // 通过 save 维护全局答案；部分修复结果可留给下一阶段，超时不代表不可行。
    void largeSearch() {
        if (beamLimit <= 0) return;
        auto begin = Clock::now(), end = min(deadline,begin + chrono::milliseconds(beamLimit));
        if(begin>=end)return;
        vector<int> ids;
        size_t m = 0;
        for (int i = 0; i < n; ++i) {
            m += obj[i].opt.size();
            if (obj[i].opt.size() > 1) ids.push_back(i);
        }
        if (ids.empty() || (!found && near.empty())) return;
        vector<Solution> starts = near;
        // 优先修复超限较少的起点；V 相同时选完整目标较好的起点。
        sort(starts.begin(), starts.end(), [&](const Solution& a, const Solution& b) {
            ld va = violation(a.s, a.t), vb = violation(b.s, b.t);
            return va != vb ? va < vb : better(a, b);
        });
        int seed = 0;
        const array<int, 3> sizes = {1000, 160, 16};
        const array<int, 3> baseWidth = {128, 512, 2048};
        const array<int, 3> budgetPercent = {50, 80, 100};
        // 全量筛选只做一次。后续阶段在排名靠前及实际尝试过的对象中重新评分，
        // 保留针对当前答案的判断，同时避免对百万候选反复做浮点评分。
        Pools pool = buildPools(found ? best : starts[seed], min(1000, (int)ids.size()));
        vector<int> shortlist;
        vector<char> listed(n);
        // 把评分池或实际选组出现过的对象加入后续重评范围，listed 保证只记录一次。
        auto remember = [&](int i) {
            if (!listed[i]) { listed[i] = true; shortlist.push_back(i); }
        };
        for (const auto& list : pool) for (const auto& candidate : list) remember(candidate.id);
        auto searchBegin = Clock::now();
        auto remaining = max(0LL, (ll)chrono::duration_cast<chrono::milliseconds>(end - searchBegin).count());
        for (int stage = 0; stage < 3 && Clock::now() < end; ++stage) {
            auto stageEnd = min(end, searchBegin + chrono::milliseconds(remaining * budgetPercent[stage] / 100));
            if (Clock::now() >= stageEnd) continue;
            int limit = min(sizes[stage], (int)ids.size());
            Solution work = found ? best : starts[seed];
            if (stage > 0) pool = buildPools(work, limit, &shortlist);
            int attempts = (stage + 1) * (m > 200000 ? 2 : 3);
            int stale = 0, hitsBefore = beamHit;
            for (int round = 0; round < attempts && Clock::now() < stageEnd; ++round) {
                vector<int> group = selectGroup(work, pool, ids, limit, round);
                if (group.empty()) break;
                for (int i : group) remember(i);
                int workBudget = m > 200000 ? 128000 : 256000;
                int width = max(baseWidth[stage], workBudget / (int)group.size());
                width = min(4096, width);
                ++stageCalls[stage];
                int before = beamHit;
                i128 oldCost = found ? best.cost : 0;
                bool wasFeasible = feasible(work);
                beam(work, group, stageEnd, width);
                if (feasible(work)) save(work);
                if(found && wasFeasible && best.cost<oldCost
                    && stageEnd-Clock::now()>chrono::milliseconds(30)){
                    // 更新资源余量后，在已筛出的对象中重算净收益，避免沿用失效的配合关系。
                    work=best;
                    pool=buildPools(best,limit,&shortlist);
                }
                stale = beamHit == before ? stale + 1 : 0;
                if (!wasFeasible && feasible(work)) break; // 修复成功后转入更细的优化阶段
                if (stale >= 2) break;
            }
            if (!feasible(work)) starts[seed] = move(work); // 保存部分修复结果，下一阶段继续
            if (!found && beamHit == hitsBefore) seed = (seed + 1) % starts.size();
        }
        beamMs = chrono::duration<double, milli>(Clock::now() - begin).count();
        if (found && beamHit) improve(best);
    }

    // 从全局快读器读取一例输入，建立 obj，汇总每个候选的最终大小及两类时间。
    // 过滤阶段链错误、恢复时延超限、单项资源超过全局预算的候选，再计算 i128 代价。
    // 为价格搜索建立归一化指标：代价减去本组最小值，再除以全体代价变化范围。
    // 返回 false 表示读入失败或有对象没有可用候选，不表示一般组合搜索已经证明无解。
    // 阶段字段 input 是局部的输入大小，::input 才是全局 FastInput 对象。
#ifndef HYBRID_LIBRARY
    bool read(bool hasFallback = false) {
        ll c, b, wr, wc, ws;
        input >> n >> c >> b >> wr >> wc >> ws;
        capacity = c; budget = b;
        spaceScale = max(1LL, c); timeScale = max(1LL, b);
        obj.resize(n);
        if (hasFallback) initial.resize(n);
        bool valid = true;
        for (int i = 0; i < n; ++i) {
            auto& item = obj[i];
            ll type, original, freq, priority, latency;
            ll fallback = -1;
            bool gotFallback = false;
            int m;
            input >> item.id >> type >> original >> freq >> priority >> latency >> m;
            if (hasFallback) input >> fallback;
            item.opt.reserve(m);
            for (int j = 0; j < m; ++j) {
                Option o;
                int stages, previous = -1;
                input >> o.id >> stages;
                o.s = original;
                bool legal = stages >= 0 && stages <= 2;
                for (int k = 0; k < stages; ++k) {
                    ll alg, input, output, t, d;
                    ::input >> alg >> input >> output >> t >> d;
                    if (alg < 1 || alg > 3 || alg == previous || input != o.s
                        || input < 0 || output < 0 || t < 0 || d < 0) legal = false;
                    previous = (int)alg;
                    o.s = output; o.t += t; o.d += d;
                }
                if (!legal || o.d > latency) continue;
                // 单个候选就超过全局预算，一定不可能出现在可行解里。
                // 同时自然处理容量或时间预算为零的情况。
                if (o.s > capacity || o.t > budget) continue;
                o.cost = (i128)wr * priority * freq * o.d
                       + (i128)wc * o.t + (i128)ws * o.s;
                item.opt.push_back(o);
                if (hasFallback && o.id == fallback) {
                    initial[i] = o;
                    gotFallback = true;
                }
            }
            if (item.opt.empty()) valid = false;
            if (hasFallback && !gotFallback) valid = false;
        }
        if (!input || !valid) return false;
        return prepare();
    }
#endif

    // 快读入口与官方函数接口共用的初始化，避免两种入口使用不同归一化规则。
    // 调用前填好 n、obj、capacity、budget；不改变候选顺序。
    bool prepare() {
        spaceScale = max((ld)1, (ld)capacity);
        timeScale = max((ld)1, (ld)budget);
        for (const auto& item : obj) if (item.opt.empty()) return false;
        // 减去每组最小代价不影响选择；按总代价变化范围统一缩放。
        // 相比按最大绝对代价缩放，这能消除各候选共有的大额常数。
        costScale = 0;costBase=0;
        for (const auto& item : obj) {
            i128 lo = item.opt[0].cost, hi = lo;
            for (const auto& o : item.opt) {
                lo = min(lo, o.cost); hi = max(hi, o.cost);
            }
            costScale += (ld)(hi - lo);
            costBase+=lo;
        }
        costScale = max((ld)1, costScale);
        for (auto& item : obj) {
            i128 lo = item.opt[0].cost;
            for (const auto& o : item.opt) lo = min(lo, o.cost);
            for (auto& o : item.opt) {
                o.value = (ld)(o.cost - lo) / costScale;
                o.space = (ld)o.s / spaceScale;
                o.time = (ld)o.t / timeScale;
            }
        }
        return true;
    }

    // 安全删项会移动下标，故在预处理结束后才把保底方案映射到当前候选。
    // 若保底候选已被支配删除，选资源不更多、完整目标不更差的替代者。
    // 所有对象分别替代后仍满足双预算；不使用删项前的下标。
    void seedInitial() {
        if (initial.size() != obj.size()) return;
        vector<int> x(n, -1);
        for (int i = 0; i < n; ++i) {
            const auto& old = initial[i];
            for (int j = 0; j < (int)obj[i].opt.size(); ++j) {
                const auto& o = obj[i].opt[j];
                if (o.s <= old.s && o.t <= old.t && !lessOption(old, o)
                    && (x[i] < 0 || lessOption(o, obj[i].opt[x[i]]))) x[i] = j;
            }
            if (x[i] < 0) return; // 非官方输入不作保底保证，仍可继续独立搜索。
        }
        save(evaluate(x));
    }

    // 安全支配删除：资源都不更多，且完整决胜顺序更优时，才可替代。
    // 不按浮点价格或“接近”关系删除候选。
    // 在每个对象内部删除被安全支配的候选，原地压缩 opt，耗时 O(Σm_i²)。
    // 替代者必须空间、压缩时间、代价都不更差，且完整目标顺序严格更优。
    // 只删除有证明可替代的选项；调用时尚未建立答案，压缩后的下标由后续重新选择。
    void simplify() {
        vector<char> keep;
        for (auto& item : obj) {
            // 先标记再原地压缩，省去每个对象一次分配和整组复制。
            keep.assign(item.opt.size(), true);
            for (int j = 0; j < (int)item.opt.size(); ++j) {
                const auto& a = item.opt[j];
                bool dominated = false;
                for (const auto& b : item.opt)
                    if (b.s <= a.s && b.t <= a.t && b.cost <= a.cost && lessOption(b,a)) {
                        dominated = true; break;
                    }
                keep[j] = !dominated;
            }
            int count = 0;
            for (int j = 0; j < (int)item.opt.size(); ++j)
                if (keep[j]) { if (count != j) item.opt[count] = item.opt[j]; ++count; }
            item.opt.resize(count);
        }
    }

    // 其余对象即使各取最小资源，该候选仍超预算，就不可能出现在可行解里。
    // 删除后立即更新下界，使一个对象的确定选择继续约束其他对象。
    // 检查并传播联合资源必要条件，允许安全删除候选和固定对象，最多传播八遍。
    // 对每个非负方向 (a,b)，维护各组 min(a*s+b*t)；与预算比较得到删项依据。
    // 同时更新 lowerSpace/lowerTime 与候选试探所用的紧方向 tightS/tightT。
    // 返回 false 表示必要条件已证实无可行组合；true 只表示没有被这些条件排除。
    // 在保存搜索起点之前调用；调用者随后重新 choose，不能沿用删项前的下标。
    bool resourceBounds() {
        vector<i128> ms(n), mt(n);
        i128 sumS=0,sumT=0;
        vector<int> order(n);iota(order.begin(),order.end(),0);
        vector<ld> span(n);
        for(int i=0;i<n;++i){
            auto& opt=obj[i].opt;
            ms[i]=opt[0].s;mt[i]=opt[0].t;
            i128 hiS=ms[i],hiT=mt[i];
            for(const auto& o:opt){
                ms[i]=min(ms[i],o.s);mt[i]=min(mt[i],o.t);
                hiS=max(hiS,o.s);hiT=max(hiT,o.t);
            }
            sumS+=ms[i];sumT+=mt[i];
            span[i]=(ld)(hiS-ms[i])/spaceScale+(ld)(hiT-mt[i])/timeScale;
        }
        // 大影响对象先处理，减少下界传播需要的扫描次数。
        // 优先传播资源变化幅度大的对象，使其删项引起的下界变化尽早约束其他对象。
        sort(order.begin(),order.end(),[&](int x,int y){
            return span[x]!=span[y]?span[x]>span[y]:x<y;
        });
        if(sumS>capacity || sumT>budget)return false;
        // 任意非负整数 a、b 都给出必要条件 sum(a*s+b*t)<=a*C+b*B。
        // 下界取每组最小加权资源；排除一个候选时，其他组仍按最乐观情况计算。
        vector<pair<ll,ll>> cuts={{1,0},{0,1},{1,1}};
        // 加入一个非负整数资源方向：先约分，再按需补充连分数给出的小整数方向。
        // 大系数缩小只是在选另一个必要条件方向；不对候选资源进行舍入。
        // 最后去重，避免对同一方向重复扫描所有候选。
        auto addCut=[&](ll a,ll b){
            ll g=gcd(a,b);a/=g;b/=g;
            if(useSimpleCuts){
                // 小扰动可能把简单资源比例变成大分数，连分数只补充检查方向。
                // 近似本身不用于删项，下面仍按真实整数计算必要条件。
                ll x=a,y=b,p0=0,p1=1,q0=1,q1=0,sa=0,sb=0;
                while(y){
                    ll v=x/y;i128 p=(i128)v*p1+p0,q=(i128)v*q1+q0;
                    if(p>1024 || q>1024)break;
                    if(p && q){sa=(ll)p;sb=(ll)q;}
                    p0=p1;p1=(ll)p;q0=q1;q1=(ll)q;
                    ll r=x%y;x=y;y=r;
                }
                if(sa && sb){
                    i128 error=(i128)a*sb-(i128)b*sa;if(error<0)error=-error;
                    if(error*100000000<=(i128)a*sb && find(cuts.begin(),cuts.end(),make_pair(sa,sb))==cuts.end()){
                        cuts.push_back({sa,sb});++simpleCuts;
                    }
                }
            }
            // 限制系数只是选择搜索方向；所有剪枝仍用精确整数，不会舍入资源。
            // N<=100000、资源为 int64 时，乘积与求和都能放进 i128。
            ll scale=(ll)(((i128)max(a,b)+999999999999LL)/1000000000000LL);
            if(scale>1){a=max(1LL,a/scale);b=max(1LL,b/scale);}
            if(find(cuts.begin(),cuts.end(),make_pair(a,b))==cuts.end())cuts.push_back({a,b});
        };
        for(ld factor:{(ld)0.0625,(ld)0.25,(ld)1,(ld)4,(ld)16}){
            ld ratio=timeScale/spaceScale*factor;
            if(ratio>=1)addCut(1000000,max(1LL,(ll)roundl(1000000/ratio)));
            else addCut(max(1LL,(ll)roundl(1000000*ratio)),1000000);
        }
        // 资源变化最大的两个对象提供额外方向：取 (s,t) 下凸包的边法向量。
        // 这能精确表示明显的资源取舍比例，同时避免遍历全体对象的所有斜率。
        for(int p=0;p<min(n,2);++p){
            const auto& opt=obj[order[p]].opt;
            vector<int> sorted(opt.size()),hull;
            iota(sorted.begin(),sorted.end(),0);
            // 按空间、时间排序后建立资源下凸包，边法向量描述候选之间的资源取舍。
            sort(sorted.begin(),sorted.end(),[&](int x,int y){return tie(opt[x].s,opt[x].t)<tie(opt[y].s,opt[y].t);});
            for(int j:sorted){
                if(!hull.empty() && (opt[j].s==opt[hull.back()].s || opt[j].t>=opt[hull.back()].t))continue;
                while(hull.size()>=2){
                    const auto& a=opt[hull[hull.size()-2]];const auto& b=opt[hull.back()];
                    i128 cross=(b.s-a.s)*(opt[j].t-b.t)-(b.t-a.t)*(opt[j].s-b.s);
                    if(cross>0)break;
                    hull.pop_back();
                }
                hull.push_back(j);
            }
            for(int j=1;j<(int)hull.size();++j){
                const auto& a=opt[hull[j-1]];const auto& b=opt[hull[j]];
                addCut((ll)(a.t-b.t),(ll)(b.s-a.s));
            }
        }
        int q=cuts.size();
        vector<vector<i128>> low(q,vector<i128>(n));
        vector<i128> sum(q),limit(q);
        bool canPrune=false;
        ld tightRatio=numeric_limits<ld>::infinity();
        for(int h=0;h<q;++h){
            auto [a,b]=cuts[h];limit[h]=(i128)a*capacity+(i128)b*budget;
            i128 maxGap=0,range=0;
            for(int i=0;i<n;++i){
                low[h][i]=(i128)a*obj[i].opt[0].s+(i128)b*obj[i].opt[0].t;
                i128 hi=low[h][i];
                for(const auto&o:obj[i].opt){
                    i128 v=a*o.s+b*o.t;low[h][i]=min(low[h][i],v);hi=max(hi,v);
                }
                sum[h]+=low[h][i];
                range+=hi-low[h][i];
                maxGap=max(maxGap,hi-low[h][i]);
            }
            if(sum[h]>limit[h])return false;
            if(a && b && range>0){
                ld ratio=(ld)(limit[h]-sum[h])/(ld)range;
                if(ratio<tightRatio){tightRatio=ratio;tightS=a;tightT=b;}
            }
            if(maxGap>limit[h]-sum[h])canPrune=true;
        }
        // 由当前加权资源下界 U 和余量 H=a*C+b*B-U 推出总空间/时间的必要下界。
        // 这些是分别成立的下界，不承诺存在一个组合能同时取到每个最小值。
        auto recordBounds=[&](){
            lowerSpace=sum[0];lowerTime=sum[1];
            for(int h=0;h<q;++h){
                auto [a,b]=cuts[h];i128 slack=limit[h]-sum[h];
                // U<=a*S+b*T<=a*C+b*B，所以 S>=C-floor(slack/a)，T 同理。
                if(a)lowerSpace=max(lowerSpace,capacity-slack/a);
                if(b)lowerTime=max(lowerTime,budget-slack/b);
            }
        };
        // 若每个方向的余量都覆盖任意单个候选的增量，本轮不可能删项，省去扫描。
        if(!canPrune){recordBounds();return true;}
        for(int pass=0;pass<8;++pass){
            bool changed=false;
            for(int i:order){
                auto& opt=obj[i].opt;size_t old=opt.size();
                // 任何一个已维护的方向都足以证实候选不可行；谓词内只读下界，删后再更新。
                opt.erase(remove_if(opt.begin(),opt.end(),[&](const Option& o){
                    for(int h=0;h<q;++h){
                        auto [a,b]=cuts[h];
                        if(sum[h]-low[h][i]+a*o.s+b*o.t>limit[h])return true;
                    }
                    return false;
                }),opt.end());
                if(opt.empty())return false;
                if(opt.size()==old)continue;
                boundRemoved+=(int)(old-opt.size());changed=true;
                for(int h=0;h<q;++h){
                    auto [a,b]=cuts[h];i128 v=a*opt[0].s+b*opt[0].t;
                    for(const auto&o:opt)v=min(v,a*o.s+b*o.t);
                    sum[h]+=v-low[h][i];low[h][i]=v;
                    if(sum[h]>limit[h])return false;
                }
            }
            if(!changed)break;
        }
        recordBounds();return true;
    }

    // 闭区间内是否含 g 的整数倍；正模偏移避免负数除法的向零取整。
    static bool containsResourceMultiple(i128 low,i128 high,ll g) {
        if(g<=0 || low>high)return false;
        i128 rem=low%g;if(rem<0)rem+=g;
        i128 offset=rem?g-rem:0;
        return offset<=high-low;
    }

    // 总资源落在已证明的窄区间时，对候选差值取模。
    // 模数仅从高频资源差值挑选；正确性来自余数总和区间，不依赖频率假设。
    bool residueBounds() {
        auto end=min(deadline,Clock::now()+chrono::milliseconds(120));
        for(int axis=0;axis<2;++axis){
            i128 lower=axis?lowerTime:lowerSpace,upper=axis?budget:capacity;
            if(lower>upper)return false;
            i128 width=upper-lower;
            auto value=[&](const Option&o){return axis?o.t:o.s;};
            // 模数来自组内差值。区间已覆盖所有可能模数的完整余数域时省去建表。
            i128 maxSpan=0;
            for(int i=0;i<n;++i){
                if((i&255)==0 && Clock::now()>=end)return true;
                i128 lo=value(obj[i].opt[0]),hi=lo;
                for(const auto&o:obj[i].opt){lo=min(lo,value(o));hi=max(hi,value(o));}
                maxSpan=max(maxSpan,hi-lo);
            }
            if(maxSpan<=width+1)continue;
            unordered_map<ll,int> frequency;
            for(int i=0;i<n;++i){
                if((i&255)==0 && Clock::now()>=end)return true;
                vector<i128> x;for(const auto&o:obj[i].opt)x.push_back(value(o));
                sort(x.begin(),x.end());x.erase(unique(x.begin(),x.end()),x.end());
                auto record=[&](i128 d){if(d>width+1 && d<=LLONG_MAX)++frequency[(ll)d];};
                for(size_t j=1;j<x.size();++j)record(x[j]-x[j-1]);
                if(x.size()>2)record(x.back()-x.front());
            }
            vector<pair<int,ll>> mods;
            for(auto [g,count]:frequency)mods.emplace_back(count,g);
            sort(mods.begin(),mods.end(),greater<pair<int,ll>>());
            if(mods.size()>6)mods.resize(6);
            for(auto [count,g]:mods){
                if(Clock::now()>=end)return true;
                vector<i128> base(n),hi(n);i128 sumBase=0,sumHi=0;
                for(int i=0;i<n;++i){
                    base[i]=value(obj[i].opt[0]);
                    for(const auto&o:obj[i].opt)base[i]=min(base[i],value(o));
                    for(const auto&o:obj[i].opt)hi[i]=max(hi[i],(value(o)-base[i])%g);
                    sumBase+=base[i];sumHi+=hi[i];
                }
                i128 low=lower-sumBase,high=upper-sumBase;
                if(!containsResourceMultiple(low-sumHi,high,g))return false;
                // 固定 r 后，R∈[r,r+sumHi-hi[i]]，X-B-R 必须包含 g 的整数倍。
                // 该判定同时处理环形跨界和精确总量包络内部的余数空洞。
                for(int i=0;i<n;++i){
                    auto& opts=obj[i].opt;size_t old=opts.size();
                    opts.erase(remove_if(opts.begin(),opts.end(),[&](const Option&o){
                        i128 r=(value(o)-base[i])%g;
                        return !containsResourceMultiple(low-r-(sumHi-hi[i]),high-r,g);
                    }),opts.end());
                    residueRemoved+=(int)(old-opts.size());
                    if(opts.empty())return false;
                }
            }
        }
        return true;
    }

    // 小规模 DFS：不离散化资源。完整搜完才标记 smallComplete。
    // N=20、每组10项仍可能很难，因此同时限制节点和时间。
    // 在 ids 上做不离散化资源的分支限界，组外采用逐对象最小代价选择。
    // 调用者通常传入全部可调整对象，组外因此都是固定对象；否则结果只针对该固定子问题。
    // 后缀四项最小值用于乐观剪枝，找到叶子时调用 save 更新全局答案。
    // 同时受传入绝对截止、500ms 阶段预算和累计 300 万节点限制。
    // 无返回值；smallComplete 仅在完整搜完时为 true，到时退出不能声称最优或无解。
    void exactSmall(const vector<int>& ids, Clock::time_point deadline) {
        int k=ids.size();
        vector<i128> s(k + 1), t(k + 1), c(k + 1), d(k + 1);
        vector<vector<int>> order(k);
        for (int i = k - 1; i >= 0; --i) {
            const auto& opt = obj[ids[i]].opt;
            i128 ms = opt[0].s, mt = opt[0].t, mc = opt[0].cost, md = opt[0].d;
            for (const auto& o : opt) { ms = min(ms,o.s); mt = min(mt,o.t); mc = min(mc,o.cost); md = min(md,o.d); }
            s[i]=s[i+1]+ms; t[i]=t[i+1]+mt; c[i]=c[i+1]+mc; d[i]=d[i+1]+md;
            order[i].resize(opt.size()); iota(order[i].begin(),order[i].end(),0);
            // 先尝试局部目标更好的候选，争取较早取得上界，加强后续分支剪枝。
            sort(order[i].begin(),order[i].end(),[&](int x,int y){return lessOption(opt[x],opt[y]);});
        }
        auto end = min(deadline,Clock::now() + chrono::milliseconds(500));
        bool stopped = false;
        Solution cur=choose(1);
        for(int i:ids){
            const auto&o=obj[i].opt[cur.x[i]];
            cur.s-=o.s;cur.t-=o.t;cur.d-=o.d;cur.cost-=o.cost;
        } // 只保留组外固定部分；DFS 不会递归遍历固定对象。
        // cur 的汇总量只包含组外和已选前缀，i 是下一个组内对象位置。
        // 剩余最小资源仍超预算，或乐观目标已输给 best 时剪枝；叶子才是一份完整组合。
        // 回溯撤销四项汇总；选择下标会在下一分支覆盖，不需复制整个向量。
        function<void(int)> dfs = [&](int i) {
            if (stopped) return;
            ++smallNodes;
            if (smallNodes > 3000000 || ((smallNodes & 1023) == 0 && Clock::now() >= end)) { stopped=true; return; }
            if (cur.s+s[i]>capacity || cur.t+t[i]>budget) return;
            if (found && make_tuple(cur.cost+c[i],cur.s+s[i],cur.t+t[i],cur.d+d[i])
                       > tie(best.cost,best.s,best.t,best.d)) return;
            if (i == k) { save(cur); return; }
            for (int j : order[i]) {
                const auto& o=obj[ids[i]].opt[j];cur.x[ids[i]]=j;
                cur.s+=o.s;cur.t+=o.t;cur.d+=o.d;cur.cost+=o.cost;
                dfs(i+1);
                cur.s-=o.s;cur.t-=o.t;cur.d-=o.d;cur.cost-=o.cost;
                if(stopped)break;
            }
        };
        dfs(0); smallComplete = !stopped;
    }

    // 每半至多约 100 万状态：两半状态、坐标和树状数组约 200 MB。
    // 编码用混合进制，长度由候选组合数决定，不限制对象数或每项占几位。
    static constexpr size_t coreLimit = 1100000;
    static constexpr size_t streamLimit = size_t(1)<<25; // 每半至多约 3355 万组合，只流式访问。
    struct Half { i128 s, t, cost, d; uint32_t code; };

    // 按传入 group 的顺序切分，并找两半枚举量最均衡的位置。
    // 超限时直接拒绝；不会只枚举一部分却声称精确。
    // 只估算组合数，不枚举方案：在 group 的现有顺序中寻找最均衡的两半。
    // 返回切分位置 p，左侧为 [0,p)，右侧为 [p,k)；空半边的组合数视为 1。
    // 两半均必须不超过 limit，无合法切分返回 -1；模搜索可能先打乱 group 的顺序。
    int splitCore(const vector<int>& group, size_t limit) const {
        int k = group.size(), split = -1;
        size_t bestCount = limit + 1;
        vector<size_t> prefix(k+1,1), suffix(k+1,1);
        // 把超过上限的乘积饱和为 limit+1，既能判准入，又避免直接乘法溢出；候选数 b 非零。
        auto multiply = [&](size_t a,size_t b) { return a > limit/b ? limit+1 : a*b; };
        for (int i=0;i<k;++i) prefix[i+1]=multiply(prefix[i],obj[group[i]].opt.size());
        for (int i=k-1;i>=0;--i) suffix[i]=multiply(suffix[i+1],obj[group[i]].opt.size());
        for (int i=0;i<=k;++i) {
            size_t count=max(prefix[i],suffix[i]);
            if (count<bestCount) { bestCount=count; split=i; }
        }
        return split;
    }

    // 双资源折半搜索：组外对象保持 start 的选择，组内枚举全部候选。
    // 右半按时间加入树状数组，查询剩余空间内代价最优的右半状态。
    // 不要求资源之间有等式关系，余量、扰动、多阶段方案统一处理。
    // 返回“是否完整搜索结束”，与“是否找到解”是两个不同概念。
    // 对 group 枚举全部候选，组外固定为 start 的选择；end 为绝对截止时间。
    // 用右半时间扫描和空间树状数组求双预算内的最优配对，完整决胜也用整数比较。
    // 有可行结果时按需改善 start，并通过 save 维护全局 best；中断前也可能已有改进。
    // 返回值只表示是否完整搜完，而非是否找到解；完整搜完但没有解也会返回 true。
    // 只有 group 覆盖全部可调整对象时，完整结果才能推广为全局最优或不可行证明。
    bool exactCore(Solution& start, vector<int> group, Clock::time_point end) {
        sort(group.begin(),group.end());
        int k=group.size(), mid=splitCore(group,coreLimit);
        if (mid<0 || Clock::now()>=end) return false;
        ++coreTried;
        i128 c=capacity-start.s, b=budget-start.t;
        vector<vector<int>> choices(k);
        for (int p=0;p<k;++p) {
            const auto& opt=obj[group[p]].opt;
            c+=opt[start.x[group[p]]].s; b+=opt[start.x[group[p]]].t;
            choices[p].resize(opt.size()); iota(choices[p].begin(),choices[p].end(),0);
            // 用方案编号的升序排名作混合进制数字，使编码顺序与该半边编号字典序一致。
            sort(choices[p].begin(),choices[p].end(),[&](int x,int y){return opt[x].id<opt[y].id;});
        }
        if (c<0 || b<0) return true; // 连组外资源都超预算，本核心不可能修好。
        bool stopped=false;
        size_t nodes=0;
        // 枚举 group[lo,hi) 的半边状态，写入 v；候选按 optionId 排名后编码。
        // 先用剩余最小空间/时间剪掉不可能符合组内预算的前缀，超时则设置 stopped。
        auto enumerate=[&](int lo,int hi,vector<Half>& v) {
            size_t count=1;
            for(int p=lo;p<hi;++p) count*=choices[p].size();
            v.reserve(count);
            vector<i128> minS(hi+1),minT(hi+1);
            for(int p=hi-1;p>=lo;--p) {
                i128 ms=obj[group[p]].opt[0].s, mt=obj[group[p]].opt[0].t;
                for(const auto&o:obj[group[p]].opt){ms=min(ms,o.s);mt=min(mt,o.t);}
                minS[p]=minS[p+1]+ms; minT[p]=minT[p+1]+mt;
            }
            // h 是已选半边前缀的真实总量与混合进制编码；到 hi 才写入半边表。
            // 每个状态独立传值，不修改完整起点，编码中的数字是 choices 内的排名。
            function<void(int,Half)> dfs=[&](int p,Half h) {
                if(stopped)return;
                if((++nodes&4095)==0 && Clock::now()>=end){stopped=true;return;}
                if(h.s+minS[p]>c || h.t+minT[p]>b)return;
                if(p==hi){v.push_back(h);return;}
                for(int j=0;j<(int)choices[p].size();++j){
                    const auto&o=obj[group[p]].opt[choices[p][j]];
                    dfs(p+1,{h.s+o.s,h.t+o.t,h.cost+o.cost,h.d+o.d,
                             h.code*(uint32_t)choices[p].size()+(uint32_t)j});
                    if(stopped)return;
                }
            };
            dfs(lo,{0,0,0,0,0});
        };
        vector<Half> left,right;
        enumerate(0,mid,left); if(stopped)return false;
        enumerate(mid,k,right); if(stopped)return false;
        if(left.empty() || right.empty())return true;
        // 排序不能中途打断。剩余时间很少时，避免再开始一大批可选排序。
        if(end!=Clock::time_point::max() && chrono::duration_cast<chrono::milliseconds>(end-Clock::now()).count()
            < 15+(ll)(left.size()+right.size())/4000)return false;
        // 左时间递减使允许的右时间不断增大；右表升序加入树状数组，避免重复插入。
        sort(left.begin(),left.end(),[](const Half& x,const Half& y){return x.t>y.t;});
        // 右表由小到大提供时间扫描顺序，符合当前时间上限的状态只插入一次。
        sort(right.begin(),right.end(),[](const Half& x,const Half& y){return x.t<y.t;});
        vector<i128> coord; coord.reserve(right.size());
        for(const auto& h:right)coord.push_back(h.s);
        sort(coord.begin(),coord.end()); coord.erase(unique(coord.begin(),coord.end()),coord.end());
        vector<int> bit(coord.size()+1,-1);
        // 比较右表下标对应的完整目标；y=-1 表示树状数组节点尚无候选。
        // 右半 code 按输入位置和有序 optionId 编码，所以同四项总量时可直接比较 code。
        auto betterHalf=[&](int x,int y){
            if(y<0)return true;
            const auto&a=right[x];const auto&z=right[y];
            return tie(a.cost,a.s,a.t,a.d,a.code)<tie(z.cost,z.s,z.t,z.d,z.code);
        };
        int li=-1,ri=-1;
        size_t next=0;
        for(int i=0;i<(int)left.size();++i){
            if((i&4095)==0 && Clock::now()>=end){stopped=true;break;}
            const auto& a=left[i];
            while(next<right.size() && right[next].t<=b-a.t){
                int pos=lower_bound(coord.begin(),coord.end(),right[next].s)-coord.begin()+1;
                for(;pos<(int)bit.size();pos+=pos&-pos)
                    if(betterHalf((int)next,bit[pos]))bit[pos]=next;
                ++next;
            }
            int pos=upper_bound(coord.begin(),coord.end(),c-a.s)-coord.begin(), j=-1;
            for(;pos>0;pos-=pos&-pos)if(bit[pos]>=0 && betterHalf(bit[pos],j))j=bit[pos];
            if(j<0)continue;
            const auto& z=right[j];
            if(li<0 || make_tuple(a.cost+z.cost,a.s+z.s,a.t+z.t,a.d+z.d,a.code,z.code)
                     < make_tuple(left[li].cost+right[ri].cost,left[li].s+right[ri].s,
                                  left[li].t+right[ri].t,left[li].d+right[ri].d,left[li].code,right[ri].code)){
                li=i;ri=j;
            }
        }
        if(li>=0){
            vector<int> x=start.x;
            // 从低位依次取混合进制数字，再通过 choices 把排名还原成 obj.opt 的实际下标。
            // 只覆盖组内相应半边，组外选择继续保留 start.x。
            auto decode=[&](uint32_t code,int lo,int hi){
                for(int p=hi-1;p>=lo;--p){
                    x[group[p]]=choices[p][code%choices[p].size()]; code/=choices[p].size();
                }
            };
            decode(left[li].code,0,mid);decode(right[ri].code,mid,k);
            auto result=evaluate(x); // 真正输出前，仍从实际候选重新求和。
            if(feasible(result)){
                if(!feasible(start)||better(result,start)){start=move(result);++coreHits;}
                save(start);
            }
        }
        return !stopped;
    }

    // 模筛选四列表：适用于能证明某项资源总量落在窄区间内的情况。
    // 区间来自整数下界，不假设 s+t 固定，也不依赖生成器参数。
    // 每轮只搜索部分余数，失败不代表无解；最后仍按两个真实预算验算。
    // 在已证明的窄资源区间内做四列表模筛选，组外仍固定为 start 的选择。
    // 只访问部分余数/分组，因此返回 false 包含不适用、超时和未命中，不是无解证明。
    // 返回 true 表示本次至少命中一份实际可行解；start 保存本次发现的较优组合，
    // 全局 best 则由 save 保证不退步。续搜进度由 modKey/modCursor/modPending 管理。
    // 小表、右表、累计配对数及绝对截止共同限制投入；找到解后只追加有限优化工作。
    bool modularCore(Solution& start, vector<int> group, Clock::time_point end) {
        modPending=false;
        const size_t tableLimit=size_t(1)<<18,pairLimit=1600000;
        const long long workLimit=64000000;
        int k=group.size();
        if(!k || Clock::now()>=end)return false;
        i128 combinations=1,allLimit=(i128)tableLimit*tableLimit*tableLimit*tableLimit;
        for(int i:group){
            if(combinations>allLimit/(int)obj[i].opt.size())return false;
            combinations*=obj[i].opt.size();
        }
        i128 c=capacity-start.s,b=budget-start.t;
        for(int i:group){const auto&o=obj[i].opt[start.x[i]];c+=o.s;b+=o.t;}
        if(c<0 || b<0)return false;
        i128 ws=capacity-lowerSpace,wt=budget-lowerTime;
        if(c/(ws+1)<8 && b/(wt+1)<8)return false;
        // 分别评估空间或时间轴：减去各组最小值，再除以所有组内差值的 gcd。
        // 返回 {整数上界, 区间宽度, gcd, 总跨度/gcd}，用于选择更值得分桶的坐标轴。
        // gcd=0 表示该轴没有可变差值；这里只换坐标，不修改真实候选资源。
        auto normalized=[&](bool space){
            i128 base=0,span=0;ll g=0;
            for(int i:group){
                i128 lo=space?obj[i].opt[0].s:obj[i].opt[0].t;
                for(const auto&o:obj[i].opt)lo=min(lo,space?o.s:o.t);
                base+=lo;
                i128 hi=lo;
                for(const auto&o:obj[i].opt){
                    i128 value=space?o.s:o.t;g=gcd(g,(ll)(value-lo));hi=max(hi,value);
                }
                span+=hi-lo;
            }
            if(!g)return array<i128,4>{0,0,0,0};
            i128 cap=(space?c:b)-base,width=space?ws:wt;
            i128 lo=max((i128)0,cap-width),hi=cap/g;
            return array<i128,4>{hi,hi-(lo+g-1)/g,g,span/g};
        };
        auto ns=normalized(true),nt=normalized(false);
        bool useSpace=ns[2] && (!nt[2] || ns[0]*(nt[1]+1)>nt[0]*(ns[1]+1));
        auto axis=useSpace?ns:nt;
        if(!axis[2])return false;
        i128 width=axis[1];
        ll capX=(ll)axis[0],capY=(ll)(useSpace?b:c),divisor=(ll)axis[2];
        // 区间太宽时，分桶没有足够区分度，直接交给其他搜索。
        if(width<0 || width+1>capX/16)return false;
        // 模筛选依靠一个余数同时覆盖多个可能解。组合数相对数值跨度太小，
        // 则不在这里消耗大量配对预算，保留其他搜索；这只是投入策略，不是无解判定。
        ld density=(ld)combinations*(ld)(width+1)/max(1.0L,(ld)axis[3]);
        if(density<1 && !useLowHash)return false;
        ll unit=(ll)(width+1);
        // 先减去每组共有的资源，再除以全部差值的 gcd，避免单位换算使余数集中。
        // 只改变搜索坐标，候选的真实资源和最终验算不变。
        vector<ll> origin(n);
        for(int i:group){
            origin[i]=(ll)(useSpace?obj[i].opt[0].s:obj[i].opt[0].t);
            for(const auto&o:obj[i].opt)origin[i]=min(origin[i],(ll)(useSpace?o.s:o.t));
        }
        struct Entry { ll x,y; uint32_t code; };
        struct Pair { ll x,y; uint32_t a,b; };
        mt19937 rng(20261025);
        bool hit=false;
        long long stopAt=workLimit;
        // 将整数键混合成 64 位哈希，用于槽位、标签和位过滤器；最终仍核对真实资源键。
        // 不用于修改资源数值，也不用于判定两个方案在数学上相等。
        auto hashValue=[](uint64_t x){
            x+=0x9e3779b97f4a7c15ULL;
            x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
            x=(x^(x>>27))*0x94d049bb133111ebULL;
            return x^(x>>31);
        };
        // 续搜跳过已完成或因表超限而放弃的批次；中途到时的那一批下次重试。
        // 范围、候选或组外预算变化时重置；不缓存旧答案下标和大表。
        if(useSchedule)sort(group.begin(),group.end());
        vector<uint64_t> key={(uint64_t)capX,(uint64_t)capY,(uint64_t)width,(uint64_t)divisor,
                              (uint64_t)useSpace,(uint64_t)useLowHash,group.size()};
        for(i128 v:{c,b}){key.push_back((uint64_t)v);key.push_back((uint64_t)(v>>64));}
        for(int i:group){
            key.push_back(i);key.push_back(obj[i].opt.size());
            for(const auto&o:obj[i].opt)key.push_back((uint64_t)o.id);
        }
        if(key!=modKey){modKey=move(key);modCursor=0;}
        else if(useSchedule && modCursor)++modResumes;
        int visited=0;modPending=true;
        for(int restart=0;restart<3 && modPairs<stopAt;++restart){
            shuffle(group.begin(),group.end(),rng);
            int mid=splitCore(group,tableLimit*tableLimit);
            if(mid<0)continue;
            vector<int> left(group.begin(),group.begin()+mid),right(group.begin()+mid,group.end());
            int lm=splitCore(left,tableLimit),rm=splitCore(right,tableLimit);
            if(lm<0 || rm<0)continue;
            int cut[5]={0,lm,mid,mid+rm,k};
            array<vector<Entry>,4> part;
            bool stopped=false;size_t nodes=0;
            for(int h=0;h<4;++h){
                // 枚举第 h 段：x 使用去公共量并除 gcd 的坐标，y 保留另一资源的真实值。
                // 只保留不超过组内预算的前缀；编码按该段各对象的实际候选数累积。
                function<void(int,Entry)> dfs=[&](int p,Entry z){
                    if(stopped)return;
                    if((++nodes&4095)==0 && Clock::now()>=end){stopped=true;return;}
                    if(p==cut[h+1]){part[h].push_back(z);return;}
                    const auto& opts=obj[group[p]].opt;
                    for(int j=0;j<(int)opts.size();++j){
                        ll x=((ll)(useSpace?opts[j].s:opts[j].t)-origin[group[p]])/divisor;
                        ll y=(ll)(useSpace?opts[j].t:opts[j].s);
                        if(x>capX-z.x || y>capY-z.y)continue;
                        dfs(p+1,{z.x+x,z.y+y,z.code*(uint32_t)opts.size()+(uint32_t)j});
                    }
                };
                dfs(cut[h],{0,0,0});
                if(stopped)return hit;
                if(part[h].empty()){modPending=false;return hit;}
            }
            uint64_t pairs=max(uint64_t(part[0].size())*part[1].size(),uint64_t(part[2].size())*part[3].size());
            int mod=4;
            while((uint64_t)mod<(pairs+499999)/500000)mod*=2;
            if((i128)capX/unit<4*mod)continue;
            int mask=mod-1;
            // 按 floor(x/unit) mod mod 建桶；桶内保留全部真实状态。
            array<vector<int>,2> begin,order;
            for(int h=0;h<2;++h){
                const auto& v=part[h*2+1];begin[h].assign(mod+1,0);order[h].resize(v.size());
                for(const auto&e:v)++begin[h][((e.x/unit)&mask)+1];
                partial_sum(begin[h].begin(),begin[h].end(),begin[h].begin());
                vector<int> pos=begin[h];
                for(int j=0;j<(int)v.size();++j)order[h][pos[(v[j].x/unit)&mask]++]=j;
            }
            // 生成第 h 个半边在指定商余数桶内的真实配对，consume 决定如何处理每一对。
            // 考虑两段余数相加的进位，再用真实配对的商重新过滤，不能只把两段商相加。
            // 返回 -1 表示截止或配对预算耗尽，0 表示本次遍历结束，1 表示回调请求提前停止。
            // 这些返回码是枚举控制信号，不直接代表找到了可行解。
            auto visit=[&](int h,const vector<int>& residues,auto consume){
                const auto& a=part[h*2];const auto& v=part[h*2+1];
                for(int i=0;i<(int)a.size();++i){
                    if((i&4095)==0 && Clock::now()>=end)return -1;
                    ll q=a[i].x/unit;
                    int buckets[6],count=0;
                    for(int r:residues)for(int carry=0;carry<(unit==1?1:2);++carry){
                        int cell=(r-(q&mask)-carry)&mask;
                        if(find(buckets,buckets+count,cell)==buckets+count)buckets[count++]=cell;
                    }
                    for(int z=0;z<count;++z)for(int p=begin[h][buckets[z]];p<begin[h][buckets[z]+1];++p){
                        if(++modPairs>stopAt || ((modPairs&4095)==0 && Clock::now()>=end))return -1;
                        const auto&e=v[order[h][p]];
                        if(e.x>capX-a[i].x || e.y>capY-a[i].y)continue;
                        ll x=a[i].x+e.x;
                        int r=(x/unit)&mask;
                        if(find(residues.begin(),residues.end(),r)==residues.end())continue;
                        if(consume(Pair{x,a[i].y+e.y,a[i].code,e.code}))return 1;
                    }
                }
                return 0;
            };
            uint32_t base=rng(),stride=rng()|1U;
            int rounds=useLowHash && density<1?mod:min(mod,32);
            for(int round=0;round<rounds && modPairs<stopAt;++round){
                int serial=visited++;
                if(useSchedule && serial<modCursor)continue;
                ++modRounds;
                int r=(base+(uint32_t)round*stride)&mask;
                vector<int> rightResidues;
                // 总 x 在 [capX-width,capX] 内。两半商之和只可能为 Q、Q-1、Q-2。
                // unit=1 时没有余数和进位，只需检查一个目标余数。
                for(int d=0;d<(unit==1?1:3);++d)rightResidues.push_back(((capX/unit)-r-d)&mask);
                vector<Pair> rightPairs;
                rightPairs.reserve(min(pairLimit,(size_t)(pairs/mod)*rightResidues.size()+100));
                bool overflow=false;
                // 右半消费者：收集状态建表；达到表大小上限时返回 true，让 visit 停止这一批。
                int status=visit(1,rightResidues,[&](Pair z){
                    if(rightPairs.size()==pairLimit){overflow=true;return true;}
                    rightPairs.push_back(z);return false;
                });
                if(status<0)return hit;
                if(overflow || rightPairs.empty()){modCursor=serial+1;continue;}
                // 把左右半的四段编码恢复为完整选择，整数重算并验算双预算，再维护本次和全局答案。
                // 首次命中后缩短后续搜索预算，避免为继续降代价耗尽收尾时间。
                // 返回 false 表示让 visit 继续枚举，即使命中了也如此；是否找到解看 hit/found。
                auto restore=[&](const Pair& l,const Pair& rr){
                    vector<int> x=start.x;uint32_t code[4]={l.a,l.b,rr.a,rr.b};
                    for(int h=0;h<4;++h)for(int p=cut[h+1]-1;p>=cut[h];--p){
                        size_t radix=obj[group[p]].opt.size();x[group[p]]=code[h]%radix;code[h]/=radix;
                    }
                    Solution result=evaluate(x);
                    if(!feasible(result))return false;
                    // 找到解后继续少量搜索，按真实目标挑更好的组合。
                    // 所有工作仍计入原有上限；最多多检查 400 万配对、32 份可行解。
                    if(!hit){
                        stopAt=min(workLimit,modPairs+4000000);
                        // 有解后只留少量时间降代价，优先确保及时输出可行解。
                        if(searchLimit>0){
                            // 找到解后按剩余时间继续优化，最多再用 400ms。
                            // 同时受多例输入分给优化阶段的时间约束。
                            auto available=min(end,polishDeadline)-Clock::now();
                            auto extra=min(chrono::duration_cast<chrono::milliseconds>(available/2),chrono::milliseconds(400));
                            end=min(end,Clock::now()+max(chrono::milliseconds(0),extra));
                        }
                    }
                    if(!hit || better(result,start))start=result;
                    hit=true;++modHits;save(result);
                    if(modHits>=32)stopAt=modPairs;
                    return false; // 继续扫描，不因第一次命中就停止。
                };
                if(unit==1 && useLowHash){
                    // 哈希标签和一位过滤器减少无效访存；命中后仍核对完整整数键。
                    size_t size=1;while(size<rightPairs.size()*2)size*=2;
                    vector<uint64_t> slots(size);
                    size_t bits=size*4,mask=bits-1;
                    vector<uint64_t> filter((bits+63)/64);
                    for(int j=0;j<(int)rightPairs.size();++j){
                        if((j&4095)==0 && Clock::now()>=end)return hit;
                        uint64_t h=hashValue(rightPairs[j].x);uint32_t tag=h>>32;
                        size_t p=h&(size-1),f=tag&mask;
                        filter[f>>6]|=uint64_t(1)<<(f&63);
                        while(slots[p] && ((uint32_t)(slots[p]>>32)!=tag || rightPairs[(uint32_t)slots[p]-1].x!=rightPairs[j].x))p=(p+1)&(size-1);
                        if(!slots[p] || rightPairs[j].y<rightPairs[(uint32_t)slots[p]-1].y)
                            slots[p]=(uint64_t(tag)<<32)|uint32_t(j+1);
                    }
                    // 左半消费者：查找右表中可配合的状态，另一预算通过后交给 restore 验算。
                    // restore 命中后仍返回 false 以继续有限优化，不能把回调返回值当作命中标志。
                    status=visit(0,vector<int>{r},[&](Pair l){
                        ll target=capX-l.x;uint64_t h=hashValue(target);uint32_t tag=h>>32;
                        size_t p=h&(size-1),f=tag&mask;
                        if(!(filter[f>>6]&(uint64_t(1)<<(f&63))))return false;
                        while(slots[p] && ((uint32_t)(slots[p]>>32)!=tag || rightPairs[(uint32_t)slots[p]-1].x!=target))p=(p+1)&(size-1);
                        if(!slots[p])return false;
                        const auto& z=rightPairs[(uint32_t)slots[p]-1];
                        return z.y<=capY-l.y && restore(l,z);
                    });
                }else if(unit==1){
                    // 确定的资源总量：哈希查精确互补值，同值只保留另一项资源最小者。
                    size_t size=1;while(size<rightPairs.size()*2)size*=2;
                    vector<int> slots(size,-1);
                    for(int j=0;j<(int)rightPairs.size();++j){
                        if((j&4095)==0 && Clock::now()>=end)return hit;
                        size_t p=hashValue(rightPairs[j].x)&(size-1);
                        while(slots[p]>=0 && rightPairs[slots[p]].x!=rightPairs[j].x)p=(p+1)&(size-1);
                        if(slots[p]<0 || rightPairs[j].y<rightPairs[slots[p]].y)slots[p]=j;
                    }
                    // 左半消费者：查找右表中可配合的状态，另一预算通过后交给 restore 验算。
                    // restore 命中后仍返回 false 以继续有限优化，不能把回调返回值当作命中标志。
                    status=visit(0,vector<int>{r},[&](Pair l){
                        ll target=capX-l.x;size_t p=hashValue(target)&(size-1);
                        while(slots[p]>=0 && rightPairs[slots[p]].x!=target)p=(p+1)&(size-1);
                        return slots[p]>=0 && rightPairs[slots[p]].y<=capY-l.y && restore(l,rightPairs[slots[p]]);
                    });
                }else{
                    // 窄区间：右表按 x 排序，前缀最小 y 同时处理两个预算。
                    if(end!=Clock::time_point::max() && chrono::duration_cast<chrono::milliseconds>(end-Clock::now()).count()
                        < 10+(ll)rightPairs.size()/5000)return hit;
                    // 按分桶轴 x 升序建前缀最小 y，随后同时满足 x 上限与另一资源预算。
                    sort(rightPairs.begin(),rightPairs.end(),[](const Pair& a,const Pair& b){return a.x<b.x;});
                    vector<int> bestPrefix(rightPairs.size());int best=0;
                    for(int j=0;j<(int)rightPairs.size();++j){
                        if(rightPairs[j].y<rightPairs[best].y)best=j;
                        bestPrefix[j]=best;
                    }
                    // 左半消费者：查找右表中可配合的状态，另一预算通过后交给 restore 验算。
                    // restore 命中后仍返回 false 以继续有限优化，不能把回调返回值当作命中标志。
                    status=visit(0,vector<int>{r},[&](Pair l){
                        auto it=upper_bound(rightPairs.begin(),rightPairs.end(),capX-l.x,
                            // 返回首个 z.x 大于查询上限的位置，前一个前缀包含全部可用右状态。
                            [](ll x,const Pair& z){return x<z.x;});
                        if(it==rightPairs.begin())return false;
                        const auto& rr=rightPairs[bestPrefix[it-rightPairs.begin()-1]];
                        return rr.y<=capY-l.y && restore(l,rr);
                    });
                }
                if(status<0)return hit;
                modCursor=serial+1;
            }
        }
        modPending=false;
        return hit;
    }

    // 四段折半：只保存四张小表，用堆按时间生成两半的组合。
    // 左半时间递减，右半时间递增；所有已满足时间的右状态中，只需记最小空间。
    // 它精确检查可行性，不比较全部可行组合的目标值。
    // 对 group 做四段流式可行性搜索，组外固定；halfLimit 限制两半组合数而非小表大小。
    // 四张小表保留完整真实状态，大半边按时间逐个生成，只维护可配合右状态的最小空间。
    // 命中时更新 start、调用 save 并返回 true；找到第一份可行解就停，不追求最小代价。
    // 返回 false 可能是不适用、超时或搜完无解，需结合 streamComplete 区分。
    // 只有覆盖全部可调整对象并完整扫完，才能据 streamComplete 判整个问题不可行。
    bool streamCore(Solution& start, const vector<int>& group, Clock::time_point end, size_t halfLimit=streamLimit) {
        int mid=splitCore(group,halfLimit),k=group.size();
        if(mid<0 || Clock::now()>=end)return false;
        vector<int> left(group.begin(),group.begin()+mid),right(group.begin()+mid,group.end());
        int lm=splitCore(left,coreLimit),rm=splitCore(right,coreLimit);
        if(lm<0 || rm<0)return false;
        int cut[5]={0,lm,mid,mid+rm,k};
        i128 c=capacity-start.s,b=budget-start.t;
        for(int i:group){const auto&o=obj[i].opt[start.x[i]];c+=o.s;b+=o.t;}
        if(c<0 || b<0)return false;
        // 两种资源可以对调。按各自“最小值到最大值”的区间衡量预算松紧，
        // 让左流从较宽松资源的大值开始，通常更早碰到紧资源下的可行搭配。
        // 只改变扫描顺序，不限制候选，不影响完整执行时的精确性。
        i128 loS=0,loT=0,spanS=0,spanT=0;
        for(int i:group){
            i128 s0=obj[i].opt[0].s,s1=s0,t0=obj[i].opt[0].t,t1=t0;
            for(const auto&o:obj[i].opt){s0=min(s0,o.s);s1=max(s1,o.s);t0=min(t0,o.t);t1=max(t1,o.t);}
            loS+=s0;loT+=t0;spanS+=s1-s0;spanT+=t1-t0;
        }
        bool exchange=(ld)(c-loS)/max((ld)1,(ld)spanS)>(ld)(b-loT)/max((ld)1,(ld)spanT);
        if(exchange)swap(c,b);
        struct Entry { ll s,t; uint32_t code; };
        array<vector<Entry>,4> part;
        bool stopped=false;
        size_t nodes=0;
        for(int h=0;h<4;++h){
            // 为第 h 段枚举真实状态；exchange 决定是否交换空间/时间的角色。
            // 前缀已超任一组内预算就不继续，只有完整到达本段末尾才放入小表。
            function<void(int,Entry)> dfs=[&](int p,Entry a){
                if(stopped)return;
                if((++nodes&4095)==0 && Clock::now()>=end){stopped=true;return;}
                if(p==cut[h+1]){part[h].push_back(a);return;}
                const auto& opts=obj[group[p]].opt;
                for(int j=0;j<(int)opts.size();++j){
                    const auto&o=opts[j];
                    ll s=(ll)(exchange?o.t:o.s),t=(ll)(exchange?o.s:o.t);
                    if(s>c-a.s || t>b-a.t)continue;
                    dfs(p+1,{a.s+s,a.t+t,a.code*(uint32_t)opts.size()+(uint32_t)j});
                }
            };
            dfs(cut[h],{0,0,0});
            if(stopped || part[h].empty())return false;
            // 小表按扫描轴排序；固定另一段的状态后，可直接形成一条有序配对行。
            sort(part[h].begin(),part[h].end(),[](const Entry& x,const Entry& y){
                return tie(x.t,x.s,x.code)<tie(y.t,y.s,y.code);
            });
        }
        // 每行是一条有序序列：固定第一段状态，依次配第二段状态。
        // 每行只保留一个待访问元素，按整数键分桶，再用小堆归并当前桶。
        struct Item { ll t; int x,y; };
        struct Stream {
            const vector<Entry>& a;
            const vector<Entry>& b;
            ll limit;
            ll after;
            bool descending;
            vector<Item> row;
            vector<uint64_t> key;
            vector<int> head,next,heap;
            uint64_t base=0;
            unsigned shift=0;
            size_t cell=0;
            // 堆比较器：让统一整数 key 最小的行位于堆顶。
            // 降序流使用 limit-t 作为 key，因此小 key 对应更大的真实时间。
            bool cmp(int x,int y)const{return key[x]>key[y];}
            // 把第 i 行当前待访问元素挂入对应高位桶的链表，不直接插入当前桶的小堆。
            // 每行只有一个活跃元素，next 保存同桶的下一行下标。
            void enqueue(int i){
                size_t h=key[i]>>shift;
                next[i]=head[h];head[h]=i;
            }
            // 当前堆为空时，跳过空桶，把下一个非空桶的所有活跃行一次建成小根堆。
            // 各行 key 单调增加，故 cell 只向后推进；所有桶耗尽后 heap 保持空。
            void prepare(){
                if(!heap.empty())return;
                while(cell<head.size() && head[cell]<0)++cell;
                if(cell==head.size())return;
                for(int i=head[cell];i>=0;i=next[i])heap.push_back(i);
                head[cell]=-1;
                // 堆内存的是行下标，实际顺序统一交给 cmp 比较该行的当前 key。
                make_heap(heap.begin(),heap.end(),[&](int x,int y){return cmp(x,y);});
            }
            // 建立两张按 t 升序小表的配对流，只访问 after < t_a+t_b <= limit 的组合。
            // 每行固定一个 a 状态，用二分定位 b 的合法范围；descending 决定行内前进方向。
            // 仅保存每行当前元素与桶头，不物化两表的整个笛卡尔积；构造完成后即可查询堆顶。
            Stream(const vector<Entry>& a,const vector<Entry>& b,ll limit,bool descending,ll after=-1)
                :a(a),b(b),limit(limit),after(after),descending(descending){
                if(limit<=after)return;
                size_t pairs=0;
                for(int i=0;i<(int)a.size();++i){
                    if(a[i].t>limit)continue;
                    int lo=after>=a[i].t ? upper_bound(b.begin(),b.end(),after-a[i].t,
                        // 排除总时间不大于 after 的前缀，保证流只访问严格位于区间内的状态。
                        [](ll t,const Entry& e){return t<e.t;})-b.begin():0;
                    int hi=upper_bound(b.begin(),b.end(),limit-a[i].t,
                        // 取总时间不超过 limit 的末端，使每行合法位置为 [lo,hi)。
                        [](ll t,const Entry& e){return t<e.t;})-b.begin();
                    if(lo>=hi)continue;
                    pairs+=hi-lo;
                    int j=descending?hi-1:lo;
                    row.push_back({a[i].t+b[j].t,i,j});
                }
                // 键单调递增。高位分桶，只在当前桶内维护小堆；整数桶不丢弃状态。
                // 按组合数分配桶，平均约两个组合一桶；桶头每张流最多 64 MB。
                // 大枚举用内存换更小的桶内堆，小枚举不分配整张大桶表。
                base=after<0?0:(uint64_t)after+1;
                uint64_t range=(uint64_t)limit-base;
                size_t cells=min(size_t(1)<<24,max(size_t(4096),pairs/2));
                while((range>>shift)>=cells)++shift;
                head.assign((range>>shift)+1,-1);
                key.resize(row.size());next.resize(row.size());
                for(int i=0;i<(int)row.size();++i){
                    key[i]=descending ? limit-row[i].t : row[i].t-base;
                    enqueue(i);
                }
                prepare();
            }
            // 判断流是否耗尽。构造和 pop 都会调用 prepare，因此无需调用者手动装载下一桶。
            bool empty()const{return heap.empty();}
            // 只读当前最早待处理的配对，不推进流；调用前必须保证 !empty()。
            // 返回内部引用，后续 pop 可能改变其内容，需要保留时应复制 Item。
            const Item& top()const{return row[heap[0]];}
            // 取出并返回当前配对，再推进同一行的 b 下标，保持每行最多一个活跃元素。
            // 新元素仍在当前桶时原地向下调整堆；跨桶时先挂入桶链表，行结束则从堆中移除。
            // 最后 prepare 下一桶。调用前必须保证非空，返回值仍是推进之前的旧配对。
            Item pop(){
                int cur=heap[0];Item z=row[cur];
                int j=z.y+(descending?-1:1);
                bool same=false;
                if(j>=0 && j<(int)b.size() && b[j].t<=limit-a[z.x].t
                    && a[z.x].t+b[j].t>after){
                    row[cur]={a[z.x].t+b[j].t,z.x,j};
                    key[cur]=descending ? limit-row[cur].t : row[cur].t-base;
                    same=(key[cur]>>shift)==cell;
                    if(!same)enqueue(cur);
                }
                int v;
                if(same)v=cur;
                else{v=heap.back();heap.pop_back();}
                // 替换堆顶，只向下调整；跨桶时挂到桶链表，当前桶处理完才建下一桶。
                size_t p=0;
                while(p*2+1<heap.size()){
                    size_t child=p*2+1;
                    if(child+1<heap.size() && cmp(heap[child],heap[child+1]))++child;
                    if(!cmp(v,heap[child]))break;
                    heap[p]=heap[child];p=child;
                }
                if(!heap.empty())heap[p]=v;
                prepare();return z;
            }
        };
        // 把左半时间切成若干不相交的区间，优先扫靠近预计可行位置的区间。
        // 每个区间都精确初始化右前缀，左右组合不重复出堆；全部区间仍覆盖完整搜索。
        // 各组选项的均值、方差只用于访问顺序，不据此删状态或判无解。
        ld mean[2]={},var[2]={};
        for(int p=0;p<k;++p){
            const auto& opts=obj[group[p]].opt;ld avg=0,v=0;
            for(const auto&o:opts)avg+=(ld)(exchange?o.s:o.t)/opts.size();
            for(const auto&o:opts){ld d=(ld)(exchange?o.s:o.t)-avg;v+=d*d/opts.size();}
            mean[p>=mid]+=avg;var[p>=mid]+=v;
        }
        ld total=var[0]+var[1],target=(ld)b/2,sigma=0;
        if(total>0){
            target=mean[0]+((ld)b-mean[0]-mean[1])*var[0]/total;
            sigma=sqrtl(var[0]*var[1]/total);
        }
        vector<ll> borders={-1,(ll)b};
        for(int q=-5;q<=5;++q)
            borders.push_back((ll)max((ld)-1,min((ld)b,floorl(target+q*sigma/2))));
        sort(borders.begin(),borders.end());borders.erase(unique(borders.begin(),borders.end()),borders.end());
        vector<int> bands(borders.size()-1);iota(bands.begin(),bands.end(),0);
        // 只改变互不重叠时间区间的访问次序：先搜估计位置附近；不据概率估计删区间。
        sort(bands.begin(),bands.end(),[&](int x,int y){
            return fabsl(((ld)borders[x]+borders[x+1])/2-target)
                 < fabsl(((ld)borders[y]+borders[y+1])/2-target);
        });
        // 第四表前缀最小空间：O(第三表大小 * log 第四表大小) 跳过整个右前缀。
        vector<int> prefix(part[3].size());int pick=0;
        for(int j=0;j<(int)part[3].size();++j){
            if(part[3][j].s<part[3][pick].s)pick=j;
            prefix[j]=pick;
        }
        for(int band:bands){
            if(Clock::now()>=end)return false;
            ll leftLimit=borders[band+1],leftAfter=borders[band];
            ll rightAfter=(ll)b-leftLimit,rightLimit=leftAfter<0?(ll)b:(ll)b-leftAfter-1;
            Stream ls(part[0],part[1],leftLimit,true,leftAfter),rs(part[2],part[3],rightLimit,false,rightAfter);
            // 每段资源均已限制在 int64 预算内。两段相加用无符号 64 位可精确容纳，
            // 热循环不必反复做 i128 运算；恢复完整答案后仍用 i128 验算。
            uint64_t cap=(uint64_t)c, time=(uint64_t)b, minSpace=cap+1;
            Item bestRight{};
            for(int i=0;i<(int)part[2].size();++i){
                if(part[2][i].t>rightAfter)continue;
                int j=upper_bound(part[3].begin(),part[3].end(),rightAfter-part[2][i].t,
                    // 查询整个右前缀的时间上限，再用 prefix 找其中空间最小的真实状态。
                    [](ll t,const Entry& e){return t<e.t;})-part[3].begin();
                if(!j)continue;
                j=prefix[j-1];
                uint64_t s=(uint64_t)part[2][i].s+part[3][j].s;
                if(s<minSpace){minSpace=s;bestRight={part[2][i].t+part[3][j].t,i,j};}
            }
            while(!ls.empty()){
                if((streamPairs&4095)==0 && Clock::now()>=end)return false;
                Item l=ls.pop();++streamPairs;
                uint64_t sl=(uint64_t)part[0][l.x].s+part[1][l.y].s;
                if(sl>cap)continue;
                while(!rs.empty() && (uint64_t)rs.top().t<=time-l.t){
                    Item r=rs.pop();++streamPairs;
                    uint64_t sr=(uint64_t)part[2][r.x].s+part[3][r.y].s;
                    if(sr<minSpace){minSpace=sr;bestRight=r;}
                    if((streamPairs&4095)==0 && Clock::now()>=end)return false;
                }
                if(minSpace>cap-sl)continue;
                vector<int> x=start.x;
                uint32_t code[4]={part[0][l.x].code,part[1][l.y].code,
                    part[2][bestRight.x].code,part[3][bestRight.y].code};
                for(int h=0;h<4;++h)for(int p=cut[h+1]-1;p>=cut[h];--p){
                    size_t radix=obj[group[p]].opt.size();x[group[p]]=code[h]%radix;code[h]/=radix;
                }
                Solution result=evaluate(x);
                if(feasible(result)){start=move(result);save(start);return true;}
            }
        }
        // 只有覆盖所有可调整对象、且没有被时限打断，才能据此判断无可行解。
        streamComplete=true;
        return false;
    }

    // 全枚举太大时，保留较大的一侧为随机游走，另一侧仍完整枚举。
    // 右半按时间排序，前缀最小空间可回答“有没有可行搭配”，每次 O(log M)。
    // 左半每次只改一个对象，O(1) 更新资源，因此能查询远多于 M 个组合。
    // 这里只找可行解，不声称已遍历全部组合，也不要求恰好取满任何预算。
    // 固定组外选择，在一个较大核心中“右半精确建表 + 左半随机游走”寻找可行解。
    // group 中应只包含至少有两个候选的对象，保证左半随机换项时存在其他选择。
    // 右半状态数不超过 coreLimit，左半每次改一个对象并用剩余双预算查询右表。
    // 返回 true 才会更新 start 并 save；false 包含不可建表、超时及有限采样未命中。
    // 它不完整枚举左半，不证明无解或目标最优；查询次数还有独立工作量上限。
    bool sampleCore(Solution& start, vector<int> group, Clock::time_point end) {
        sort(group.begin(),group.end());
        int k=group.size(), mid=k;
        size_t count=1;
        while(mid>0 && count<=coreLimit/obj[group[mid-1]].opt.size()){
            count*=obj[group[--mid]].opt.size();
        }
        if(mid==0 || mid==k || Clock::now()>=end)return false;
        i128 c=capacity-start.s,b=budget-start.t;
        for(int i:group){c+=obj[i].opt[start.x[i]].s;b+=obj[i].opt[start.x[i]].t;}
        if(c<0 || b<0)return false;
        // 修复只关心资源和选择编号，使用紧凑记录，避免查询时读取无关代价。
        // 右半资源已限制在剩余预算内，所以可安全存入 int64。
        struct Entry { ll s,t; uint32_t code; };
        vector<Entry> right;right.reserve(count);
        bool stopped=false;
        size_t nodes=0;
        // 仅枚举 [mid,k) 的右半；记录资源和选择编码即可，暂不保存目标代价。
        // 通过前缀预算过滤保证紧凑的 int64 资源记录安全，最终命中仍用 i128 重新汇总。
        function<void(int,Entry)> dfs=[&](int p,Entry h){
            if(stopped)return;
            if((++nodes&4095)==0 && Clock::now()>=end){stopped=true;return;}
            if(h.s>c || h.t>b)return;
            if(p==k){right.push_back(h);return;}
            const auto& opts=obj[group[p]].opt;
            for(int j=0;j<(int)opts.size();++j){
                const auto&o=opts[j];
                if(o.s>c-h.s || o.t>b-h.t)continue;
                dfs(p+1,{h.s+(ll)o.s,h.t+(ll)o.t,h.code*(uint32_t)opts.size()+(uint32_t)j});
            }
        };
        dfs(mid,{0,0,0});
        if(stopped || right.empty())return false;
        // 保留完整右表，只按时间排序；每个时间前缀随后维护可用的最小空间及其编码。
        sort(right.begin(),right.end(),[](const Entry& x,const Entry& y){return x.t<y.t;});
        vector<ll> times(right.size()),space(right.size());
        vector<uint32_t> codes(right.size());
        int bestRight=0;
        for(int i=0;i<(int)right.size();++i){
            if(right[i].s<right[bestRight].s)bestRight=i;
            times[i]=right[i].t;space[i]=right[bestRight].s;codes[i]=right[bestRight].code;
        }
        vector<Entry>().swap(right);
        // 数值分桶仅作查询索引，不合并、不丢弃任何状态。
        // 先定位小段，再在段内二分，避免每次在百万状态上做随机访存。
        // 用时间差的高位作单调索引，桶数随状态数增长。
        // 只需移位，不在每次查询中进行宽整数除法；桶内仍做精确二分。
        int bucketBits=0,rangeBits=0;
        while((size_t(1)<<bucketBits)<times.size())++bucketBits;
        uint64_t range=(uint64_t)(times.back()-times.front());
        for(uint64_t v=range;v;v>>=1)++rangeBits;
        int buckets=1<<bucketBits,shift=max(0,rangeBits-bucketBits);
        ll lo=times.front();
        // 把不小于 lo 的时间映射到查询索引桶；低于 lo 的查询由调用者单独处理。
        // 桶只缩短 upper_bound 的范围，所有真实时间和前缀最小空间都保留，没有近似合并。
        auto cellOf=[&](ll value){return (int)min((uint64_t)buckets-1,(uint64_t)(value-lo)>>shift);};
        vector<int> begin(buckets+1);
        size_t next=0;
        for(int cell=0;cell<=buckets;++cell){
            while(next<times.size() && cellOf(times[next])<cell)++next;
            begin[cell]=next;
        }
        vector<int> pick(mid);
        i128 s=0,t=0;
        for(int p=0;p<mid;++p){
            pick[p]=start.x[group[p]];
            const auto&o=obj[group[p]].opt[pick[p]];s+=o.s;t+=o.t;
        }
        mt19937 rng(20261025);
        // 查询上限随右半状态数增长，限制建表之后的摊销工作量。
        // 即使不设置墙钟时限，也不会无限随机搜索。
        size_t queryLimit=min(size_t(20000000),16*times.size());
        for(size_t iteration=0;iteration<queryLimit;++iteration){
            if((iteration&4095)==0 && Clock::now()>=end)return false;
            ++sampleQueries;
            if(s<=c && t<=b){
                i128 limit=b-t;
                int cell=limit<lo ? 0 : cellOf((ll)limit);
                auto it=upper_bound(times.begin()+begin[cell],times.begin()+begin[cell+1],(ll)limit);
                if(it!=times.begin()){
                    int j=(int)(it-times.begin()-1);
                    if(space[j]<=c-s){
                        vector<int> x=start.x;
                        for(int p=0;p<mid;++p)x[group[p]]=pick[p];
                        uint32_t code=codes[j];
                        for(int p=k-1;p>=mid;--p){
                            size_t radix=obj[group[p]].opt.size();
                            x[group[p]]=code%radix;code/=radix;
                        }
                        auto result=evaluate(x);
                        if(feasible(result)){start=move(result);save(start);return true;}
                    }
                }
            }
            int p=rng()%mid;
            const auto& opts=obj[group[p]].opt;
            int j=(pick[p]+1+rng()%(opts.size()-1))%opts.size();
            s+=opts[j].s-opts[pick[p]].s;t+=opts[j].t-opts[pick[p]].t;
            pick[p]=j;
        }
        return false;
    }

    // 已有可行解后，用有理价格安全删除不可能改善答案的候选。
    // Q=D*c+A*s+H*t，L=sum(min Q)-A*capacity-H*budget。
    // 若 Q-min Q>D*UB-L 就可删除；严格大于才删，保留同代价的决胜方案。
    // 每组先减去各项最小值，减少量级。浮点只用来选整数系数，删除条件全部用整数。
    // 仅在 found=true、已有可行上界时执行；价格来自之前的启发式，但删除判据用整数。
    // 把价格转成有理数，检查运算范围，再删除不可能属于 cost<=best.cost 可行解的候选。
    // 成功删项后重映射 best.x、清空旧 near、重建 prices，防止候选压缩导致下标失效。
    // 返回 true 表示确实应用了删项；false 也可能是没必要、时间不足或整数范围不足。
    // 所有检查完成前不修改候选，当前最好答案和所有同代价潜在决胜解都必须保留。
    bool pruneAtPrice(Clock::time_point end,ld ls,ld lt,bool* completed=nullptr) {
        if(completed)*completed=false;
        if(!found)return false;
        size_t m=0;for(const auto& item:obj)m+=item.opt.size();
        if(end-Clock::now()<chrono::milliseconds(80+m/2000))return false;
        auto start=Clock::now();
        // 统一累计本次剪枝耗时并原样返回 changed，覆盖中途跳过和成功两种退出。
        auto done=[&](bool changed,bool complete=false){
            if(completed)*completed=complete;
            priceCutMs+=chrono::duration<double,milli>(Clock::now()-start).count();return changed;
        };
        const i128 limit=i128(1)<<120;
        // 安全累加非负量：只有 x+y 不超过预设 limit 时才写回，失败不进行危险加法。
        auto add=[&](i128& x,i128 y){if(y<0 || y>limit-x)return false;x+=y;return true;};
        // 仅判断非负乘积是否在 limit 内，不实际乘法；先处理 x=0，避免除零和乘法溢出。
        auto mul=[&](i128 x,i128 y){return !x || y<=limit/x;};
        struct Base { i128 c,s,t,low; };
        vector<Base> base(n);
        i128 sumC=0,sumS=0,sumT=0,rangeC=0,rangeS=0,rangeT=0;
        for(int i=0;i<n;++i){
            if((i&1023)==0 && Clock::now()>=end)return done(false);
            const auto& opt=obj[i].opt;
            if(opt.size()>15)return done(false);
            auto& v=base[i];v={opt[0].cost,opt[0].s,opt[0].t,0};
            i128 hc=v.c,hs=v.s,ht=v.t;
            for(const auto&o:opt){v.c=min(v.c,o.cost);v.s=min(v.s,o.s);v.t=min(v.t,o.t);
                hc=max(hc,o.cost);hs=max(hs,o.s);ht=max(ht,o.t);}
            if(!add(sumC,v.c)||!add(sumS,v.s)||!add(sumT,v.t)||!add(rangeC,hc-v.c)
                ||!add(rangeS,hs-v.s)||!add(rangeT,ht-v.t))return done(false);
        }
        i128 c=capacity-sumS,b=budget-sumT;
        if(c<0 || b<0)return done(false);
        ld ps=ls*costScale/spaceScale,pt=lt*costScale/timeScale;
        if(!isfinite(ps)||!isfinite(pt)||ps<0||pt<0)return done(false);
        i128 d=1000000,a=0,t=0;
        for(;d;d/=10){
            if(ps*(ld)d>=(ld)(limit/2)||pt*(ld)d>=(ld)(limit/2))continue;
            a=(i128)roundl(ps*(ld)d);t=(i128)roundl(pt*(ld)d);
            // 检查一个覆盖全部后续运算的上界，避免乘加溢出。
            i128 rs=rangeS,rt=rangeT;
            if(!add(rs,c)||!add(rt,b)||!mul(d,rangeC)||!mul(a,rs)||!mul(t,rt))continue;
            i128 bound=d*rangeC;
            if(add(bound,a*rs)&&add(bound,t*rt))break;
        }
        if(!d)return done(false);
        vector<i128> q;q.reserve(m);i128 low=0;
        for(int i=0;i<n;++i){
            if((i&1023)==0 && Clock::now()>=end)return done(false);
            auto& v=base[i];v.low=limit;
            for(const auto&o:obj[i].opt){
                i128 value=d*(o.cost-v.c)+a*(o.s-v.s)+t*(o.t-v.t);
                q.push_back(value);v.low=min(v.low,value);
            }
            low+=v.low;
        }
        i128 lower=low-a*c-t*b,gap=d*(best.cost-sumC)-lower;
        if(gap<0)return done(false);
        vector<unsigned short> keep(n);size_t pos=0;int removed=0,fixed=0;
        for(int i=0;i<n;++i){
            for(int j=0;j<(int)obj[i].opt.size();++j,++pos)
                if(q[pos]-base[i].low<=gap)keep[i]|=1U<<j;else ++removed;
            // 先全部检查，再修改候选。当前最好解必须完整保留。
            if(!(keep[i]&(1U<<best.x[i])))return done(false);
            if(obj[i].opt.size()>1 && __builtin_popcount(keep[i])==1)++fixed;
        }
        if(!removed)return done(false,true);
        if(end-Clock::now()<chrono::milliseconds(20+m/10000))return done(false);
        near.clear();prices.clear(); // 旧的不可行组合和连续缓存使用旧下标，不能继续引用。
        for(int i=0;i<n;++i){
            auto& opt=obj[i].opt;int count=0,old=best.x[i];
            for(int j=0;j<(int)opt.size();++j)if(keep[i]&(1U<<j)){
                if(j==old)best.x[i]=count;
                if(count!=j)opt[count]=opt[j];
                ++count;
            }
            opt.resize(count);
            for(const auto&o:opt)prices.push_back({o.value,o.space,o.time});
        }
        priceRemoved+=removed;priceFixed+=fixed;
        return done(true,true);
    }

    // 每个方向独立提供必要条件，依次取交集；不混用不同方向的 gap。
    bool pruneByPrice(Clock::time_point end,bool* completed=nullptr) {
        if(completed)*completed=true;
        auto run=[&](ld s,ld t){
            bool finished=false;
            bool changed=pruneAtPrice(end,s,t,&finished);
            if(completed && !finished)*completed=false;
            return changed;
        };
        bool changed=run(guideS,guideT);
        changed=run(0,0)||changed;
        for(auto [bound,s,t]:priceGuides){
            if(s==guideS && t==guideT)continue;
            changed=run(s,t)||changed;
        }
        return changed;
    }

    // 围绕当前最好解做多对象分支限界；组外始终固定为 best。
    // 允许单项增价和临时超预算，只有剩余资源下界仍超限才剪枝。
    // 多组价格后缀下界分别限制累计 regret，严格大于 UB 才剪枝。
    // 正式字段范围下 q 及其总和小于 2^116；小整数系数不使用浮点剪枝。
    bool improveBoundedCore(vector<int> group,Clock::time_point end,int nodeLimit=100000) {
        if(!found || group.empty() || Clock::now()>=end)return false;
        vector<int> canonical=group;sort(canonical.begin(),canonical.end());
        auto makeKey=[&](){
            vector<i128> key;
            i128 space=capacity-best.s,time=budget-best.t;
            for(int i:canonical){const auto&o=obj[i].opt[best.x[i]];space+=o.s;time+=o.t;}
            key.push_back(space);key.push_back(time);
            for(int i:canonical){
                key.push_back(i);key.push_back(best.x[i]);key.push_back(obj[i].opt.size());
                for(const auto&o:obj[i].opt){
                    key.push_back(o.id);key.push_back(o.s);key.push_back(o.t);
                    key.push_back(o.cost);key.push_back(o.d);
                }
            }
            return key;
        };
        if(completedBoundedCores.count(makeKey())){++boundedCacheHits;return true;}
        const i128 D=1024;
        auto coefficient=[](ld v)->i128 {
            if(!isfinite(v) || v<=0)return 0;
            return (i128)roundl(min(v,1e12L));
        };
        i128 A=coefficient(guideS*costScale/spaceScale*(ld)D);
        i128 H=coefficient(guideT*costScale/timeScale*(ld)D);
        struct Direction {i128 a,h;vector<i128> suffix;};
        vector<Direction> directions;
        auto addDirection=[&](i128 a,i128 h){
            for(const auto& d:directions)if(d.a==a && d.h==h)return;
            if(directions.size()<4)directions.push_back({a,h,{}});
        };
        addDirection(A,H);
        for(auto [bound,s,t]:priceGuides)
            addDirection(coefficient(s*costScale/spaceScale*(ld)D),
                         coefficient(t*costScale/timeScale*(ld)D));
        auto q=[&](const Option&o){return D*o.cost+A*o.s+H*o.t;};
        // 分支优先尝试收益对象；同值稳定排序。每组仍保留全部候选。
        stable_sort(group.begin(),group.end(),[&](int a,int b){
            auto gain=[&](int i){i128 low=obj[i].opt[0].cost;
                for(const auto&o:obj[i].opt)low=min(low,o.cost);
                return obj[i].opt[best.x[i]].cost-low;};
            return gain(a)>gain(b);
        });
        int k=group.size();
        vector<i128> ss(k+1),tt(k+1),cc(k+1);
        for(auto& d:directions)d.suffix.resize(k+1);
        vector<vector<int>> order(k);
        Solution cur=best;
        for(int p=k-1;p>=0;--p){
            int i=group[p];const auto& opts=obj[i].opt;
            i128 s=opts[0].s,t=opts[0].t,c=opts[0].cost;
            for(const auto&o:opts){s=min(s,o.s);t=min(t,o.t);c=min(c,o.cost);}
            ss[p]=ss[p+1]+s;tt[p]=tt[p+1]+t;cc[p]=cc[p+1]+c;
            for(auto& d:directions){
                auto weighted=[&](const Option&o){return D*o.cost+d.a*o.s+d.h*o.t;};
                i128 low=weighted(opts[0]);for(const auto&o:opts)low=min(low,weighted(o));
                d.suffix[p]=d.suffix[p+1]+low;
            }
            order[p].resize(opts.size());iota(order[p].begin(),order[p].end(),0);
            stable_sort(order[p].begin(),order[p].end(),[&](int a,int b){
                i128 x=q(opts[a]),y=q(opts[b]);return x!=y?x<y:lessOption(opts[a],opts[b]);
            });
            const auto&o=opts[cur.x[i]];
            cur.s-=o.s;cur.t-=o.t;cur.cost-=o.cost;cur.d-=o.d;
        }
        int nodes=0;bool stopped=false;
        function<void(int)> visit=[&](int p){
            if(stopped)return;
            ++boundedNodes;
            if(++nodes>nodeLimit || ((nodes&255)==0 && Clock::now()>=end)){stopped=true;return;}
            if(cur.s+ss[p]>capacity || cur.t+tt[p]>budget || cur.cost+cc[p]>best.cost)return;
            for(const auto& d:directions){
                i128 lower=D*cur.cost+d.a*cur.s+d.h*cur.t+d.suffix[p]-d.a*capacity-d.h*budget;
                if(lower>D*best.cost)return;
            }
            if(p==k){save(cur);return;}
            int i=group[p];
            for(int j:order[p]){
                const auto&o=obj[i].opt[j];cur.x[i]=j;
                cur.s+=o.s;cur.t+=o.t;cur.cost+=o.cost;cur.d+=o.d;
                visit(p+1);
                cur.s-=o.s;cur.t-=o.t;cur.cost-=o.cost;cur.d-=o.d;
                if(stopped)break;
            }
        };
        visit(0); // 局部/限节点搜索，不设置 smallComplete。
        if(!stopped){
            if(completedBoundedCores.size()>=32)completedBoundedCores.erase(completedBoundedCores.begin());
            // 以最终组内选择生成键，避免改进后错误缓存旧起点。
            completedBoundedCores.insert(makeKey());
        }
        return !stopped;
    }

    // 调度前检查替代搜索是否真的能执行；只有局部修复可用时，不抢占模搜索预算。
    // 只读地判断候选试探是否真的能运行，供预算调度和 shortlist 共用。
    // ids 应是全部可调整对象下标；检查最少二选一的组合数、联合资源余量/跨度和剩余时间。
    // true 只表示值得且能够进入试探，不保证有可行解；false 时不应为它抢走模搜索预算。
    bool canShortlist(const vector<int>& ids,Clock::time_point end) const {
        const size_t halfLimit=size_t(1)<<(useSmallShortlist?25:27);
        if(!useShortlist||found||!tightS||!tightT||ids.empty())return false;
        size_t left=1,right=1;
        for(int p=0;p<(int)ids.size();++p){auto& v=p<(int)ids.size()/2?left:right;
            if(v>halfLimit/2)return false;
            v*=2;
        }
        i128 low=0,range=0;
        // 沿已选紧方向计算候选的真实加权资源；组内排序等价于按相对最小值的额外占用排序。
        auto value=[&](const Option&o){return tightS*o.s+tightT*o.t;};
        for(const auto& item:obj){i128 lo=value(item.opt[0]),hi=lo;
            for(const auto&o:item.opt){lo=min(lo,value(o));hi=max(hi,value(o));}
            low+=lo;range+=hi-lo;
        }
        i128 slack=(i128)tightS*capacity+(i128)tightT*budget-low;
        // 已做必要条件剪枝后，单项增量往往都不超过余量，不能要求比例极小。
        // 只要总增量跨度至少是余量的四倍，就值得试探低占用候选。
        return slack>=0 && range>0 && slack<=range/4 && end-Clock::now()>=chrono::milliseconds(250);
    }

    // 联合资源余量很紧时，先在少量低额外占用候选中试探；失败后恢复完整候选。
    // 只用于完整候选集已超出流式搜索范围的实例，不把子空间搜完当作无解证明。
    // 在暂时缩小的候选集里试探：每组取低额外占用的两项，再按差值补少量第三项。
    // 进入前先用 canShortlist 判适用性；暂存完整 opt，组外固定对象不参与限制。
    // 返回 true 表示子空间命中并已还原 start/best 的原候选下标；否则只表示试探未命中。
    // 无论成败都恢复完整候选，且恢复 streamComplete，不能把子空间无解当作全局无解。
    // prices 和 near 仍对应原候选顺序，恢复前不拿它们做价格扫描或再次修复。
    bool shortlist(Solution& start,const vector<int>& ids,Clock::time_point end) {
        const size_t halfLimit=size_t(1)<<(useSmallShortlist?25:27);
        if(!canShortlist(ids,end))return false;
        // 沿已选紧方向计算候选的真实加权资源；组内排序等价于按相对最小值的额外占用排序。
        auto value=[&](const Option&o){return tightS*o.s+tightT*o.t;};
        auto begin=Clock::now();++shortTried;
        vector<vector<int>> order(ids.size());
        vector<vector<Option>> full(ids.size());
        vector<pair<i128,int>> extra;
        for(int p=0;p<(int)ids.size();++p){
            int i=ids[p];full[p]=move(obj[i].opt);
            auto& rank=order[p];rank.resize(full[p].size());iota(rank.begin(),rank.end(),0);
            // rank 保存完整候选中的下标：先选低加权资源，再按真实目标完整决胜。
            sort(rank.begin(),rank.end(),[&](int x,int y){
                i128 a=value(full[p][x]),b=value(full[p][y]);
                return a!=b?a<b:lessOption(full[p][x],full[p][y]);
            });
            obj[i].opt={full[p][rank[0]],full[p][rank[1]]};
            if(rank.size()>2)extra.push_back({value(full[p][rank[2]])-value(full[p][rank[1]]),p});
        }
        sort(extra.begin(),extra.end());
        for(auto [gap,p]:extra){
            int i=ids[p];obj[i].opt.push_back(full[p][order[p][2]]);
            if(splitCore(ids,halfLimit)<0)obj[i].opt.pop_back();
        }
        Solution cur=choose(1);
        bool complete=streamComplete;
        bool hit=streamCore(cur,ids,min(end-chrono::milliseconds(120),begin+chrono::milliseconds(1600)),halfLimit);
        streamComplete=complete; // 子空间的完整性不能传给主问题。
        for(int p=0;p<(int)ids.size();++p){
            int i=ids[p];
            if(hit){ll id=obj[i].opt[best.x[i]].id;
                for(int j=0;j<(int)full[p].size();++j)if(full[p][j].id==id){best.x[i]=j;break;}}
            obj[i].opt=move(full[p]);
        }
        if(hit){start=best;++shortHits;}
        shortMs+=chrono::duration<double,milli>(Clock::now()-begin).count();
        return hit;
    }

    // 规模过大时重新选一组更少的对象，保持收益、互补资源的选组比例。
    // 不能排序后按编号删末尾，否则会破坏之前的评分结果。
    // 按评分选精确重选的核心；若组内两半组合数超 limit，就减小数量后重新选组。
    // 每次重选都保留收益与互补资源的名额，再按输入位置排序，不按编号截掉末尾对象。
    // 返回首个符合组合数限制的非空组；没有可用组时返回空向量，不修改答案。
    vector<int> coreGroup(const Solution& a,const Pools& pool,const vector<int>& ids,
                          int count,int round,size_t limit) const {
        for(;count>0;--count){
            auto group=selectGroup(a,pool,ids,count,round);
            sort(group.begin(),group.end());
            if(!group.empty() && splitCore(group,limit)>=0)return group;
        }
        return {};
    }

    // 在最好可行解附近尝试一组互相配合的替换，不要求试探中的每一步都可行。
    // 先锁定一至两个降代价目标，再从释放空间/时间的候选池中贪心补足资源。
    // 每次最多补八步；始终只在完整组合可行且严格降代价时更新 best。
    // 失败、超时都丢弃副本，不影响已保存的答案；它是启发式，不是精确邻域枚举。
    // 复用局部重选已经建立的评分池，避免为大规模输入额外扫描全部候选。
    void improveIncumbent(const Pools& pool,Clock::time_point end) {
        if(!found || Clock::now()>=end)return;
        auto begin=Clock::now();end=min(end,deadline);
        for(int pass=0;pass<2 && Clock::now()<end;++pass){
            vector<int> donors;
            vector<char> listed(n);
            // 两类资源都留名额；不能只按总代价或单一资源挑配合对象。
            for(int type:{1,2})for(int k=0;k<min(64,(int)pool[type].size());++k){
                int i=pool[type][k].id;
                if(!listed[i]){listed[i]=true;donors.push_back(i);}
            }
            bool changed=false;
            int targets=min(24,(int)pool[0].size());
            for(int p=0;p<targets && Clock::now()<end;++p){
                for(int count=1;count<=2 && Clock::now()<end;++count){
                    Solution cur=best;
                    vector<char> locked(n);
                    // 一次或两次收益替换：两项目标也可能共同支付一次腾挪的代价。
                    for(int k=p;k<min(p+count,(int)pool[0].size());++k){
                        auto goal=pool[0][k];int i=goal.id,j=goal.choice;
                        if(obj[i].opt[j].cost>=obj[i].opt[cur.x[i]].cost)continue;
                        replace(cur,i,j);locked[i]=true;
                    }
                    if(cur.cost>=best.cost)continue;
                    ++chainTried;
                    for(int step=0;step<=8 && Clock::now()<end;++step){
                        if(feasible(cur)){
                            // 从原始候选重算，只有验算后的可行改进才能进入全局答案。
                            cur=evaluate(cur.x);
                            if(feasible(cur) && better(cur,best)){
                                save(cur);++chainHits;changed=true;
                            }
                            break;
                        }
                        if(step==8)break;
                        int pick=-1,choice=-1;
                        ld bestRatio=numeric_limits<ld>::infinity(),bestGain=0;
                        i128 ds=max((i128)0,cur.s-capacity),dt=max((i128)0,cur.t-budget);
                        for(int i:donors){
                            if(locked[i])continue;
                            const auto& old=obj[i].opt[cur.x[i]];
                            for(int j=0;j<(int)obj[i].opt.size();++j){
                                const auto& o=obj[i].opt[j];
                                i128 dc=o.cost-old.cost;
                                // 中途可暂时增价；后面的负代价配合者仍可能带来整组净收益。
                                // 八步和截止限制试探，只有完整可行改善才能进入 best。
                                i128 ns=max((i128)0,cur.s+o.s-old.s-capacity);
                                i128 nt=max((i128)0,cur.t+o.t-old.t-budget);
                                // 先用整数计算超限量的变化，避免大数相减后才转浮点。
                                ld gain=(ld)(ds-ns)/spaceScale+(ld)(dt-nt)/timeScale;
                                if(gain<=0)continue;
                                ld ratio=(ld)dc/gain;
                                if(ratio<bestRatio || (ratio==bestRatio && gain>bestGain)){
                                    bestRatio=ratio;bestGain=gain;pick=i;choice=j;
                                }
                            }
                        }
                        if(pick<0)break;
                        replace(cur,pick,choice);
                    }
                }
            }
            if(!changed)break;
        }
        chainMs+=chrono::duration<double,milli>(Clock::now()-begin).count();
    }

    // 用离线二维前缀查询搜索不同对象的双点交换，不依赖小候选池。
    // 对当前 best 搜索不同对象的双点替换，只接受严格降代价且双预算仍可行的组合。
    // K 为替换总数；排序 O(K log K)，扫描最多使用本次剩余的 50ms。
    // 所有差值都相对同一份旧 best 计算，扫描中不逐对修改答案，结束后只应用最好的一对。
    // 同代价配对按 s/t/d/编号完整决胜；通过 evaluate/feasible 复核后才 save。
    // 每个树状数组节点保留不同对象的前两名，排除同对象配对；空间 O(K)。
    // 到时中断可使用已找到的改善；排序不能中断，不保证严格毫秒截止。
    void improvePair(const vector<int>& ids,Clock::time_point end) {
        if(!found || Clock::now()>=end)return;
        size_t count=0;for(int i:ids)count+=obj[i].opt.size()-1;
        if(count<2)return;
        auto begin=Clock::now();end=min(end,begin+chrono::milliseconds(50));
        struct Move {int i,j;i128 s,t,c,d;};
        vector<Move> moves;moves.reserve(count);
        for(int i:ids){
            const auto& old=obj[i].opt[best.x[i]];
            for(int j=0;j<(int)obj[i].opt.size();++j)if(j!=best.x[i]){
                const auto&o=obj[i].opt[j];
                moves.push_back({i,j,o.s-old.s,o.t-old.t,o.cost-old.cost,o.d-old.d});
            }
        }
        int pa=-1,pb=-1;i128 dc=0,ds=0,dt=0,dd=0;
        auto consider=[&](int a,int b){
            const auto&x=moves[a];const auto&y=moves[b];
            if(x.i==y.i)return;
            i128 c=x.c+y.c;if(c>=0 || c>dc)return;
            i128 s=x.s+y.s,t=x.t+y.t,d=x.d+y.d;
            if(best.s+s>capacity || best.t+t>budget)return;
            auto value=make_tuple(c,s,t,d),old=make_tuple(dc,ds,dt,dd);
            if(pa>=0 && value>old)return;
            if(pa>=0 && value==old){
                // 两个组合只可能在这四个位置不同，不必复制整条答案作字典序比较。
                array<int,4> pos={x.i,y.i,moves[pa].i,moves[pb].i};sort(pos.begin(),pos.end());
                bool win=false;
                for(int i:pos){
                    int u=i==x.i?x.j:i==y.i?y.j:best.x[i];
                    int v=i==moves[pa].i?moves[pa].j:i==moves[pb].i?moves[pb].j:best.x[i];
                    if(obj[i].opt[u].id!=obj[i].opt[v].id){win=obj[i].opt[u].id<obj[i].opt[v].id;break;}
                }
                if(!win)return;
            }
            pa=a;pb=b;dc=c;ds=s;dt=t;dd=d;
        };
        // 相同数值时比较单次替换后的完整编号序列。固定查询替换后，
        // 这个次序仍成立，因此节点只需保留不同对象的前两名。
        auto lessMove=[&](int a,int b){
            if(b<0)return true;
            const auto& x=moves[a];const auto& y=moves[b];
            auto vx=make_tuple(x.c,x.s,x.t,x.d),vy=make_tuple(y.c,y.s,y.t,y.d);
            if(vx!=vy)return vx<vy;
            if(x.i==y.i)return obj[x.i].opt[x.j].id<obj[y.i].opt[y.j].id;
            int i=min(x.i,y.i);
            ll u=obj[i].opt[i==x.i?x.j:best.x[i]].id;
            ll v=obj[i].opt[i==y.i?y.j:best.x[i]].id;
            return u<v;
        };
        struct Top { int a=-1,b=-1; };
        auto insert=[&](Top& top,int v){
            if(top.a>=0 && moves[top.a].i==moves[v].i){
                if(lessMove(v,top.a))top.a=v;
            }else if(top.b>=0 && moves[top.b].i==moves[v].i){
                if(lessMove(v,top.b))top.b=v;
            }else if(top.a<0 || lessMove(v,top.a)){top.b=top.a;top.a=v;}
            else if(top.b<0 || lessMove(v,top.b))top.b=v;
            if(top.b>=0 && lessMove(top.b,top.a))swap(top.a,top.b);
        };
        vector<int> order(moves.size());iota(order.begin(),order.end(),0);
        sort(order.begin(),order.end(),[&](int a,int b){return moves[a].s<moves[b].s;});
        vector<i128> times;times.reserve(count);
        for(const auto& m:moves)times.push_back(m.t);
        sort(times.begin(),times.end());times.erase(unique(times.begin(),times.end()),times.end());
        vector<Top> bit(times.size()+1);
        i128 rs=capacity-best.s,rt=budget-best.t;
        size_t pos=0;
        // 空间阈值 rs-ds 随倒序查询单调增大；负差值同样适用。
        for(auto it=order.rbegin();it!=order.rend();++it){
            if(Clock::now()>=end)break;
            int a=*it;
            while(pos<order.size() && moves[order[pos]].s<=rs-moves[a].s){
                int b=order[pos++];
                size_t p=lower_bound(times.begin(),times.end(),moves[b].t)-times.begin()+1;
                for(;p<bit.size();p+=p&-p)insert(bit[p],b);
                if((pos&1023)==0 && Clock::now()>=end)break;
            }
            if(Clock::now()>=end)break;
            Top top;
            size_t p=upper_bound(times.begin(),times.end(),rt-moves[a].t)-times.begin();
            for(;p;p-=p&-p){
                if(bit[p].a>=0)insert(top,bit[p].a);
                if(bit[p].b>=0)insert(top,bit[p].b);
            }
            ++pairChecks;
            int b=top.a;
            if(b>=0 && moves[b].i==moves[a].i)b=top.b;
            if(b>=0)consider(a,b);
        }
        if(pa>=0){
            auto x=best.x;x[moves[pa].i]=moves[pa].j;x[moves[pb].i]=moves[pb].j;
            auto cur=evaluate(x);
            if(feasible(cur) && better(cur,best)){save(cur);++pairHits;}
        }
        pairMs+=chrono::duration<double,milli>(Clock::now()-begin).count();
    }

    // 一次双点查询只应用最好的一对；更新答案后，其他交换可能继续带来收益。
    // 只有上一轮完整扫完且确实改进才重启，避免大规模输入反复排序却扫不完。
    // 最多四轮，共用已有收尾截止；额外一轮还需留出上一轮两倍耗时的余量。
    void improvePairs(const vector<int>& ids,Clock::time_point end) {
        end=min(end,deadline);
        size_t moves=0;for(int i:ids)moves+=obj[i].opt.size()-1;
        if(!found || moves<2)return;
        for(int round=0;round<4 && Clock::now()<end;++round){
            auto begin=Clock::now();
            int hits=pairHits;long long checks=pairChecks;
            improvePair(ids,end);
            if(pairHits==hits || pairChecks-checks!=(long long)moves)break;
            auto elapsed=Clock::now()-begin;
            if(end-Clock::now()<max(Clock::duration(chrono::milliseconds(5)),elapsed*2))break;
        }
    }

    // 相同增量聚合为类型，在两类替换中精确搜索数量，允许共享对象但每个对象只改一次。
    bool bulkExchange(Clock::time_point end) {
        end=min(end,deadline);
        if(!useBulkExchange || !found || end-Clock::now()<chrono::milliseconds(15))return false;
        auto start=Clock::now(),searchEnd=end-chrono::milliseconds(10);++bulkCalls;
        auto finish=[&](bool hit){bulkMs+=chrono::duration<double,milli>(Clock::now()-start).count();return hit;};
        using Key=array<i128,4>;
        // 类型键固定为 (Δ空间,Δ压缩时间,Δ代价,Δ恢复时间)，均相对于本次进入时的 best。
        // 最后才一次性更新 best，保证统计频次、类型成员和数量公式使用同一基准。
        auto delta=[&](int i,int j){const auto& a=obj[i].opt[best.x[i]];const auto& b=obj[i].opt[j];
            return Key{b.s-a.s,b.t-a.t,b.cost-a.cost,b.d-a.d};};
        map<Key,int> frequency;
        int samples=min(n,2048);
        // 均匀抽取对象位置，避免先为所有替换建立大 map；只有样本至少出现两次的类型入围。
        for(int p=0;p<samples;++p){
            int i=(long long)p*n/samples;
            for(int j=0;j<(int)obj[i].opt.size();++j)if(j!=best.x[i]){
                auto k=delta(i,j);if(k[2]<0 || k[0]<0 || k[1]<0)++frequency[k];
            }
            if(Clock::now()>=searchEnd)return finish(false);
        }
        vector<pair<int,Key>> ranked;for(auto [k,count]:frequency)if(count>=2)ranked.push_back({count,k});
        sort(ranked.begin(),ranked.end(),greater<pair<int,Key>>());if(ranked.size()>16)ranked.resize(16);
        if(ranked.empty())return finish(false);
        struct Type {Key d;vector<pair<int,int>> members;};
        vector<Type> types;map<Key,int> index;
        for(auto [count,k]:ranked){index[k]=types.size();types.push_back({k,{}});}
        for(int i=0;i<n;++i){
            for(int j=0;j<(int)obj[i].opt.size();++j)if(j!=best.x[i]){
                auto it=index.find(delta(i,j));if(it==index.end())continue;
                auto& members=types[it->second].members;
                // 同对象多个候选若四项增量完全相同，保留 OptionId 最小者；数量不能重复计对象。
                if(!members.empty() && members.back().first==i){
                    int& old=members.back().second;if(obj[i].opt[j].id<obj[i].opt[old].id)old=j;
                }else members.emplace_back(i,j);
            }
            if((i&255)==0 && Clock::now()>=searchEnd)return finish(false);
        }
        bulkTypes=max(bulkTypes,(int)types.size());
        for(auto& t:types){
            // 成员原本按输入位置递增。同固定数量下，先取会减小 ID 的早位置，再取增大 ID 的晚位置。
            // 这优化了所选类型内部的编号序列；不同类型对四项总量相同时，下文保留先遇到的一对。
            auto cut=stable_partition(t.members.begin(),t.members.end(),[&](auto x){
                return obj[x.first].opt[x.second].id<obj[x.first].opt[best.x[x.first]].id;});
            reverse(cut,t.members.end()); // 固定数量时，编号改善优先靠前，编号增大优先靠后。
        }
        types.push_back({Key{0,0,0,0},{}}); // 无需提供者时也可批量应用单类替换。
        // C++ 负数整数除法向零截断；约束边界需要数学 floor/ceil，且这里除数始终为正。
        auto floorDiv=[](i128 x,i128 d){i128 q=x/d;if(x%d<0)--q;return q;};
        auto ceilDiv=[](i128 x,i128 d){i128 q=x/d;if(x%d>0)++q;return q;};
        struct Pick {int a=-1,b=-1,x=0,y=0;i128 c=0,s=0,t=0,d=0;} chosen;
        vector<int> mark(n);bool stopped=false;
        i128 freeS=capacity-best.s,freeT=budget-best.t;
        for(int a=0;a+1<(int)types.size() && !stopped;++a){
            const auto& A=types[a];if(A.d[2]>=0 || A.members.empty())continue;
            for(auto [i,j]:A.members)mark[i]=a+1;
            for(int b=0;b<(int)types.size() && !stopped;++b){
                const auto& B=types[b];
                if(b==a || (b+1<(int)types.size() && B.d[0]>=0 && B.d[1]>=0))continue;
                int overlap=0;for(auto [i,j]:B.members)if(mark[i]==a+1)++overlap;
                // 两个集合可重叠。可分配互斥成员的充要条件是 x<=|A|、y<=|B|、x+y<=|A并B|。
                int unionSize=(int)A.members.size()+(int)B.members.size()-overlap;
                for(int x=0;x<=(int)A.members.size();++x){
                    if((x&255)==0 && Clock::now()>=searchEnd){stopped=true;break;}
                    i128 lo=0,hi=min((int)B.members.size(),unionSize-x);
                    // 固定 A 的数量 x 后，每项资源约束变为 coefficient*y <= rhs。
                    // 正系数给 y 上界，负系数给 y 下界，零系数则检查 x 本身是否已超限。
                    auto restrict=[&](i128 coefficient,i128 rhs){
                        if(coefficient>0)hi=min(hi,floorDiv(rhs,coefficient));
                        else if(coefficient<0)lo=max(lo,ceilDiv(-rhs,-coefficient));
                        else if(rhs<0){lo=1;hi=0;}
                    };
                    restrict(B.d[0],freeS-A.d[0]*x);restrict(B.d[1],freeT-A.d[1]*x);
                    if(lo>hi)continue;
                    // 四项总量均为 y 的线性函数，按 (cost,s,t,d) 首个非零斜率选择区间端点。
                    // B 全零时只有虚拟空类型，数量区间就是 [0,0]。
                    i128 slope=B.d[2];if(!slope)slope=B.d[0];if(!slope)slope=B.d[1];if(!slope)slope=B.d[3];
                    int y=(int)(slope<0?hi:lo);
                    i128 c=A.d[2]*x+B.d[2]*y;if(c>=0)continue;
                    i128 s=A.d[0]*x+B.d[0]*y,t=A.d[1]*x+B.d[1]*y,d=A.d[3]*x+B.d[3]*y;
                    if(chosen.a<0 || make_tuple(c,s,t,d)<tie(chosen.c,chosen.s,chosen.t,chosen.d))
                        chosen={a,b,x,y,c,s,t,d};
                }
            }
        }
        if(chosen.a<0 || Clock::now()>=end)return finish(false);
        auto choices=best.x;
        // 优先从 A 的独占成员取，再用共享成员；给 B 留下足够的共享名额。
        vector<char> inB(n),used(n);
        for(auto [i,j]:types[chosen.b].members)inB[i]=true;
        int left=chosen.x;
        for(int shared=0;shared<2;++shared)for(auto [i,j]:types[chosen.a].members){
            if(left && (bool)inB[i]==(bool)shared){choices[i]=j;used[i]=true;--left;}
        }
        if(left)return finish(false);
        left=chosen.y;
        for(auto [i,j]:types[chosen.b].members)if(left && !used[i]){choices[i]=j;used[i]=true;--left;}
        if(left)return finish(false);
        auto candidate=evaluate(choices);
        // 聚合只是加速找替换数量；落地仍从具体对象候选重算，只保存严格降价的可行组合。
        if(feasible(candidate) && candidate.cost<best.cost){
            save(candidate);++bulkHits;bulkObjects+=chosen.x+chosen.y;return finish(true);
        }
        return finish(false);
    }

    // 基础阶段结束后继续利用剩余预算：轮换核心并逐步扩大单次节点预算。
    // 不把中断核心视作无收益；已完成的相同核心仍由精确键缓存跳过。
    void extendPolish(vector<int> ids,Clock::time_point end) {
        end=min(end,deadline);
        if(!useExtraSearch || !found || smallComplete || end-Clock::now()<chrono::milliseconds(60))return;
        auto originalDeadline=deadline;deadline=end; // 让仅检查全局截止的辅助函数也遵守收尾预留。
        auto start=Clock::now();int idle=0;
        for(int round=0;round<64 && end-Clock::now()>chrono::milliseconds(60);++round){
            if(round%4==0 && usePriceCut)pruneByPrice(end);
            ids.clear();for(int i=0;i<n;++i)if(obj[i].opt.size()>1)ids.push_back(i);
            if(ids.empty()){smallComplete=true;break;}
            if(splitCore(ids,200000)>=0){
                Solution cur=best;
                if(exactCore(cur,ids,min(end,Clock::now()+chrono::milliseconds(160)))){smallComplete=true;break;}
            }
            if(end-Clock::now()<chrono::milliseconds(60))break;
            auto pool=buildPools(best,64,&ids);
            if(end-Clock::now()<chrono::milliseconds(40))break;
            auto wide=selectGroup(best,pool,ids,min(64,(int)ids.size()),31+round);
            if(wide.empty())break;
            Solution old=best;auto before=boundedNodes;
            int nodes=100000*(1<<min(2,round/4));
            auto remaining=chrono::duration_cast<chrono::milliseconds>(end-Clock::now()).count();
            auto slice=chrono::milliseconds(max(1LL,min(120LL,remaining/2)));
            ++extraRounds;
            bool complete=improveBoundedCore(wide,min(end,Clock::now()+slice),nodes);
            if(complete && wide.size()==ids.size()){smallComplete=true;break;}
            if(better(best,old)){++extraHits;idle=0;improve(best);}
            else if(boundedNodes==before){if(++idle>=8)break;}
            else idle=0;
            // 小核换一种轮转，保留高效的折半优化；不重复扩大大表。
            if(round%2==1 && end-Clock::now()>chrono::milliseconds(70)){
                ld logs=0;for(int i:ids)logs+=logl((ld)obj[i].opt.size());
                int count=min((int)ids.size(),max(1,(int)(2*logl(50000.L)*ids.size()/logs)));
                auto group=coreGroup(best,pool,ids,count,37+round,50000);
                if(group.empty())continue;
                Solution cur=best,prior=best;
                bool done=exactCore(cur,group,min(end,Clock::now()+chrono::milliseconds(70)));
                if(done && group.size()==ids.size()){smallComplete=true;break;}
                if(better(best,prior))++extraHits;
            }
        }
        extraMs+=chrono::duration<double,milli>(Clock::now()-start).count();
        deadline=originalDeadline;
    }

    // 所有未证明最优的可行解都从这里收尾，而不是各分支找到解就直接退出。
    // 每次替换都保留当前最好答案；两次不同选组均无改善时停止，不必用满时限。
    // 统一优化已找到的可行解，共用最多 700ms，且受整例和多例分配的优化截止约束。
    // 先做单点改进、适用的补充搜索和小核心重选，再安全缩核，最后尝试全量双点收尾。
    // ids 传值，是为了删项后重建可调整对象列表而不影响外层；全程保留最好可行答案。
    // 只有覆盖全部剩余选择且完整求完时才标记 smallComplete，不把局部最优当全局最优。
    void polish(vector<int> ids,Clock::time_point end) {
        auto start=Clock::now();
        auto extendedEnd=min(end-chrono::milliseconds(120),polishDeadline);
        end=min(extendedEnd,start+chrono::milliseconds(700));
        if(!found || ids.empty() || end-start<chrono::milliseconds(40))return;
        auto finish=end;
        // 有至少两项替换且还有时间时，为全量双点查询预留一小段收尾预算。
        // 返回是否已预留；缩核后可以再次检查。
        auto reservePair=[&](){
            if(!usePair)return false;
            size_t count=0;for(int i:ids)count+=obj[i].opt.size()-1;
            if(count<2)return false;
            auto left=chrono::duration_cast<chrono::milliseconds>(end-Clock::now()).count();
            if(left<10)return false;
            end-=chrono::milliseconds(min(50LL,left/5));return true;
        };
        bool pairReserved=reservePair();
        // polish 内价格固定，候选仅由价格剪枝压缩。只记忆完整且无删项的一遍。
        bool cutStable=false;i128 cutCost=0;int cutRemoved=-1;
        auto refreshCuts=[&](){
            if(!usePriceCut)return;
            if(cutStable && cutCost==best.cost && cutRemoved==priceRemoved){++priceCacheHits;return;}
            bool completed=false;
            bool changed=pruneByPrice(end,&completed);
            cutStable=completed && !changed;cutCost=best.cost;cutRemoved=priceRemoved;
        };
        improve(best);
        if(useBulkExchange)bulkExchange(min(end,Clock::now()+chrono::milliseconds(60)));
        // 已知可行解先收紧上界，再用多个价格方向缩核。
        if(usePair)improvePair(ids,min(end,Clock::now()+chrono::milliseconds(25)));
        refreshCuts();
        ids.clear();for(int i=0;i<n;++i)if(obj[i].opt.size()>1)ids.push_back(i);
        if(ids.empty()){smallComplete=true;return;}
        // 先前由价格或近似 DP 找到解时，窄区间模搜索也可能继续降低代价。
        // 已尝试过模搜索就不从同一随机种子重跑，避免重复建表。
        if(useMod && modRounds==0 && end-Clock::now()>chrono::milliseconds(250)){
            Solution cur=best;
            modularCore(cur,ids,min(end,Clock::now()+chrono::milliseconds(300)));
        }
        // 小规模先用已有答案作上界，再补一小段 DFS；不在取得起点前盲搜。
        if(ids.size()<=20 && smallNodes==0 && end-Clock::now()>chrono::milliseconds(100)){
            exactSmall(ids,min(end,Clock::now()+chrono::milliseconds(120)));
            if(smallComplete){polishMs=chrono::duration<double,milli>(Clock::now()-start).count();return;}
        }
        const size_t limit=200000;
        Pools chainPool; // 复用最后一次有效评分；候选缩核后必须清空，不能沿用旧下标。
        // 先做完整候选上的局部改进，取得更紧的上界，再安全缩核。
        // 这样也保留已有搜索路径，避免候选减少后选组变化反而错过一次改进。
        for(int phase=0;phase<3;++phase){
            if(phase){
                refreshCuts();
                chainPool=Pools{};
                ids.clear();for(int i=0;i<n;++i)if(obj[i].opt.size()>1)ids.push_back(i);
                if(ids.empty()){smallComplete=true;break;}
                // 只有确实能跑双点检查时才预留时间，避免大核白白损失搜索预算。
                if(!pairReserved)pairReserved=reservePair();
                // 若全部剩余对象已能完整枚举，求完即证明全局最优。
                if(splitCore(ids,limit)>=0){
                    Solution cur=best;
                    if(exactCore(cur,ids,min(end,Clock::now()+chrono::milliseconds(220)))){
                        smallComplete=true;break;
                    }
                }
            }
            ld logs=0;size_t candidates=0;
            for(int i:ids){logs+=logl((ld)obj[i].opt.size());candidates+=obj[i].opt.size();}
            int count=min((int)ids.size(),max(1,(int)(2*logl((ld)limit)*ids.size()/logs)));
            auto poolBudget=chrono::milliseconds(20+candidates/5000);
            if(end-Clock::now()<poolBudget+chrono::milliseconds(40))break;
            auto pool=buildPools(best,64,&ids);
            int stale=0;
            int rounds=phase?2:4;
            for(int round=0;round<rounds && end-Clock::now()>chrono::milliseconds(40);++round){
                auto group=coreGroup(best,pool,ids,count,round,limit);
                if(group.empty())break;
                Solution old=best,cur=best;
                ++polishRounds;
                // 较大的核心允许多个提供者与收益对象同时改变，不受折半表乘积限制。
                auto wide=selectGroup(best,pool,ids,min(64,(int)ids.size()),round+phase*4);
                improveBoundedCore(wide,min(end,Clock::now()+chrono::milliseconds(30)));
                cur=best;
                bool complete=exactCore(cur,group,min(end,Clock::now()+chrono::milliseconds(220)));
                if(complete && group.size()==ids.size()){smallComplete=true;break;}
                if(better(best,old)){
                    ++polishHits;stale=0;
                    improve(best);
                    if(end-Clock::now()>poolBudget+chrono::milliseconds(80))pool=buildPools(best,64,&ids);
                }else if(++stale>=2)break;
            }
            if(useIncumbent)chainPool=move(pool);
            if(smallComplete)break;
        }
        // 先保留精确小核的机会，再用未耗尽的局部预算做多对象微调。
        // 评分池不重复全量扫描；双点收尾预留的时间也不挪用。
        if(useIncumbent && !smallComplete && !chainPool[0].empty()
            && end-Clock::now()>chrono::milliseconds(5))
            improveIncumbent(chainPool,min(end,Clock::now()+chrono::milliseconds(60)));
        if(usePair && !smallComplete)improvePairs(ids,finish);
        if(!smallComplete)extendPolish(ids,extendedEnd);
        polishMs=chrono::duration<double,milli>(Clock::now()-start).count();
    }

    // 本例总调度入口：安全预处理/直接最优判断、组合数允许的精确搜索、便宜起点，
    // 再按适用条件调度流式搜索、模筛选、候选试探、局部核心和随机查询。
    // 没有全局替代策略时保留模搜索预算；有可行解后统一交给 polish，并重新求和。
    // 返回 true 表示已经找到并通过整数预算检查的答案，不表示一定最优。
    // 返回 false 可能是必要条件证实不可能，也可能仅仅是启发式未找到；对外不能一概称无解。
    bool solve() {
        auto end=deadline;
        simplify();
        Solution a=choose(1);
        if(feasible(a)){save(a);smallComplete=true;return true;}
        if(!resourceBounds())return false;
        if(!residueBounds())return false;
        seedInitial();
        a=choose(1); save(a);
        if(feasible(a)){smallComplete=true;return true;}
        vector<int> ids;
        for(int i=0;i<n;++i)if(obj[i].opt.size()>1)ids.push_back(i);
        bool normalStream=splitCore(ids,streamLimit)>=0;
        // 固定对象已由组外资源扣除；是否全量精确搜索只看两半候选乘积。
        if(splitCore(ids,coreLimit)>=0){
            smallComplete=exactCore(a,ids,end);
            if(smallComplete)return found;
        }
        // 大规模仍先用价格、单点修复和分阶段近似 DP，先做便宜的工作。
        int oldLimit=beamLimit;
        if(searchLimit>0)
            beamLimit=min(beamLimit,(int)max(0LL,chrono::duration_cast<chrono::milliseconds>(end-Clock::now()).count()/2));
        solveBase(normalStream); beamLimit=oldLimit;
        if(smallComplete)return found;
        if(Clock::now()>=end)return found;
        Solution cur=found?best:(!near.empty()?near[0]:a);
        const size_t trialLimit=size_t(1)<<28;
        bool extended=!normalStream && splitCore(ids,trialLimit)>=0;
        // 先拿到便宜起点。超出常规流式范围的实例先给四表试探机会，DFS 放在后面。
        if(!found && !extended && ids.size()<=20){
            exactSmall(ids,end);
            if(smallComplete)return found;
            if(found)cur=best;
        }
        // 全体组合仍能流式扫完时，先补上确定性的可行性搜索，避免靠随机碰关键组合。
        if(!found && normalStream){
            streamCore(cur,ids,end);
            if(streamComplete)return false;
        }
        if(!found && useMod){
            auto modEnd=end;
            if(useSchedule && !normalStream && (extended || canShortlist(ids,end))){
                // 先给模搜索一段预算，给流式搜索或候选试探留出机会。
                auto left=chrono::duration_cast<chrono::milliseconds>(end-Clock::now()).count();
                modEnd=min(end,Clock::now()+chrono::milliseconds(max(0LL,min(300LL,left/4))));
            }
            modularCore(cur,ids,modEnd);
        }
        if(!found && useShortlist && !normalStream && !extended){
            shortlist(cur,ids,end);
            // 试探会分配和释放较大的桶表，后面的兜底不能再吃满整例截止。
            // 只对实际进入过试探的分支留额外收尾时间，不影响其他搜索路径。
            if(shortTried)end-=chrono::milliseconds(120);
        }
        // 扩大的是可试探范围，不承诺扫完。四张小表仍各受 coreLimit 限制。
        // 留出 120ms 给释放桶表和其他搜索，避免仅改大组合数常量造成超时。
        if(!found && extended && end-Clock::now()>chrono::milliseconds(180)){
            ++extendedTried;
            auto trialEnd=min(end-chrono::milliseconds(120),Clock::now()+chrono::milliseconds(1600));
            streamCore(cur,ids,trialEnd,trialLimit);
            if(streamComplete)return false;
        }
        if(!found && extended && ids.size()<=20 && end-Clock::now()>chrono::milliseconds(50)){
            exactSmall(ids,min(end,Clock::now()+chrono::milliseconds(120)));
            if(smallComplete)return found;
        }
        if(found){polish(ids,end);best=evaluate(best.x);return feasible(best);}
        if(Clock::now()>=end)return false;
        auto pool=buildPools(cur,64,&ids);
        ld logCount=0;
        for(int i:ids)logCount+=logl((ld)obj[i].opt.size());
        int count=ids.empty()?0:min((int)ids.size(),max(1,(int)(2*logl((ld)coreLimit)*ids.size()/logCount)));
        for(int round=0;round<2 && Clock::now()<end && count>0;++round){
            if(!found && !near.empty())cur=near[round%near.size()];
            auto group=coreGroup(cur,pool,ids,count,round,coreLimit);
            if(group.empty())break;
            auto remaining=chrono::duration_cast<chrono::milliseconds>(end-Clock::now()).count();
            auto coreEnd=Clock::now()+chrono::milliseconds(max(0LL,remaining)/2);
            bool complete=exactCore(cur,group,coreEnd);
            if(complete && group.size()==ids.size()){smallComplete=true;return found;}
            if(found)break; // 修好后统一进入优化阶段。
        }
        if(!found && useSchedule && modPending && modPairs<64000000
            && end-Clock::now()>chrono::milliseconds(100)){
            // 先除再乘，--search-ms 0 的无限截止也不会使 duration 乘法溢出。
            auto resumeEnd=Clock::now()+(end-Clock::now())/3*2;
            modularCore(cur,ids,resumeEnd);
        }
        if(!found && Clock::now()<end){
            auto group=selectGroup(cur,pool,ids,64,0);
            sampleCore(cur,group,end);
        }
        if(found){polish(ids,end);best=evaluate(best.x);return feasible(best);}
        return false;
    }

    // 建立三种简单起点，运行资源价格迭代，再修复 near 中接近可行的组合。
    // exactNext=true 表示后面已有常规全量流式搜索：尚未可行时先跳过昂贵近似 DP，
    // 让全局配对尽早开始；已有可行解时仍可用 largeSearch 做联合改进。
    // 所有好结果经 save 保留；返回是否已有可行解，不代表后续搜索不再有改进空间。
    bool solveBase(bool exactNext=false) {
        Solution a = choose(1);
        save(a);
        // 无约束最优组合已经满足预算时，也就是完整决胜规则下的最优解。
        if (feasible(a)) return true;
        save(choose(2));
        save(choose(3));

        ld ls = 0, lt = 0;
        size_t m = 0;
        for (const auto& item : obj) m += item.opt.size();
        prices.clear();prices.reserve(m);
        for(const auto& item:obj)for(const auto& o:item.opt)
            prices.push_back({o.value,o.space,o.time});
        int rounds = max(16, min(80, (int)(8000000 / max((size_t)1, m))));
        auto priceEnd=deadline;
        if(searchLimit>0)priceEnd=Clock::now()+(deadline-Clock::now())/3;
        ld bestBound=-numeric_limits<ld>::infinity();
        for (int round = 0; round < rounds; ++round) {
            if(Clock::now()>=priceEnd)break;
            ++priceRounds;
            a = choose(0, ls, lt);
            save(a);
            // 用近似拉格朗日下界挑选价格；浮点结果仅用于选组，不作安全剪枝。
            ld bound=(ld)(a.cost-costBase)/costScale
                +ls*(ld)(a.s-capacity)/spaceScale+lt*(ld)(a.t-budget)/timeScale;
            if(bound>bestBound){bestBound=bound;guideS=ls;guideT=lt;}
            if(isfinite(bound)){
                bool duplicate=false;
                for(auto [v,s,t]:priceGuides)if(s==ls && t==lt)duplicate=true;
                if(!duplicate){
                    priceGuides.emplace_back(bound,ls,lt);
                    sort(priceGuides.begin(),priceGuides.end(),greater<tuple<ld,ld,ld>>());
                    if(priceGuides.size()>4)priceGuides.resize(4);
                }
            }
            ld step = 1 / sqrtl((ld)round + 1);
            ld ds = (ld)(a.s - capacity) / spaceScale;
            ld dt = (ld)(a.t - budget) / timeScale;
            // 限制单轮涨幅，避免严重超限时价格突然跳得过远。
            ds = max((ld)-1, min((ld)1, ds));
            dt = max((ld)-1, min((ld)1, dt));
            ls = max((ld)0, ls + step * ds);
            lt = max((ld)0, lt + step * dt);
        }

        // 先跨越价格阈值，批量生成完整组合，再交给原有修复与局部精修。
        i128 beforeRefine=found?best.cost:0;
        refinePrices(min(priceEnd,Clock::now()+chrono::milliseconds(120)));
        if(found && best.cost<beforeRefine && usePriceCut){
            pruneByPrice(priceEnd);
            bool fixed=true;for(const auto& item:obj)if(item.opt.size()>1){fixed=false;break;}
            if(fixed){smallComplete=true;best=evaluate(best.x);return true;}
        }

        if(found && useBulkExchange)bulkExchange(min(deadline,Clock::now()+chrono::milliseconds(80)));

        // 修复时不再修改 near，避免遍历容器时发生失效。
        for (auto& start : near) {
            repair(start);
            if (feasible(start)) save(start);
        }
        if (found) improve(best);
        // 能直接做全量流式配对时，先让便宜的价格与单点修复尝试。
        // 尚未可行则立即交给精确配对，避免先做一大轮近似 DP。
        if(found || !exactNext)largeSearch();
        if (!found) return false;
        // 输出前从候选重新求和，不依赖增量更新结果。
        best = evaluate(best.x);
        return feasible(best);
    }
};

// 程序入口：解析开关，读取用例数，为每例创建独立 Solver 并分配共享总时间。
// read/solve 失败时向 stderr 说明原因并返回非零，不输出该例超预算的伪答案。
// 成功时从实际候选再汇总，用原对象编号和方案编号缓冲输出；统计只写 stderr。
// 默认每例搜索软截止 1800ms，多例共享 18500ms；--search-ms 0 取消这两层截止。
#ifndef HYBRID_LIBRARY
int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    bool stats = false;
    bool hasFallback = false;
    int beamLimit = 400;
    int searchLimit = 1800;
    bool useMod=true,useRegret=true,usePriceCut=true,useShortlist=true;
    bool usePair=true,useSimpleCuts=true,useSchedule=true,useLowHash=false,useSmallShortlist=false;
    bool useIncumbent=true,useExtraSearch=true;
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if (arg == "--stats") stats = true;
        else if (arg == "--fallback-input") hasFallback = true;
        else if(arg=="--no-mod")useMod=false;
        else if(arg=="--no-regret")useRegret=false;
        else if(arg=="--no-price-cut")usePriceCut=false;
        else if(arg=="--no-shortlist")useShortlist=false;
        else if(arg=="--pair")usePair=true;
        else if(arg=="--no-pair")usePair=false;
        else if(arg=="--no-incumbent")useIncumbent=false;
        else if(arg=="--no-extra-search")useExtraSearch=false;
        else if(arg=="--simple-cuts")useSimpleCuts=true;
        else if(arg=="--no-simple-cuts")useSimpleCuts=false;
        else if(arg=="--schedule")useSchedule=true;
        else if(arg=="--no-schedule")useSchedule=false;
        else if(arg=="--low-hash")useLowHash=true;
        else if(arg=="--no-low-hash")useLowHash=false;
        else if(arg=="--small-shortlist")useSmallShortlist=true;
        else if(arg=="--large-shortlist")useSmallShortlist=false;
        else if (arg == "--beam-ms" && i + 1 < argc)
            beamLimit = max(0, min(60000, atoi(argv[++i])));
        else if (arg == "--search-ms" && i + 1 < argc)
            searchLimit = max(0, min(60000, atoi(argv[++i])));
        else { cerr << "Usage: baseline_hybrid [--fallback-input] [--stats] [--beam-ms 400] [--search-ms 1800] [--no-mod] [--no-regret] [--no-price-cut] [--no-shortlist] [--pair] [--no-incumbent] [--simple-cuts] [--schedule] [--low-hash] [--small-shortlist]\n"; return 1; }
    }
    int q;
    if (!(input >> q)) return 0;
    auto totalEnd=Solver::Clock::now()+chrono::milliseconds(18500);
    for (int tc = 1; tc <= q; ++tc) {
        Solver solver;
        solver.beamLimit = beamLimit;
        solver.searchLimit = searchLimit;
        if(searchLimit>0)solver.deadline=min(totalEnd,solver.begin+chrono::milliseconds(searchLimit));
        if(searchLimit>0)solver.polishDeadline=min(solver.deadline,
            solver.begin+(totalEnd-solver.begin)/(q-tc+1)); // 多例输入按剩余例数分配优化余量。
        solver.useMod=useMod;solver.useRegret=useRegret;
        solver.usePriceCut=usePriceCut;solver.useShortlist=useShortlist;
        solver.usePair=usePair;solver.useSimpleCuts=useSimpleCuts;solver.useSchedule=useSchedule;
        solver.useIncumbent=useIncumbent;solver.useExtraSearch=useExtraSearch;
        solver.useLowHash=useLowHash;solver.useSmallShortlist=useSmallShortlist;
        if (!solver.read(hasFallback)) {
            cerr << "Case #" << tc << ": invalid input or no legal candidate\n";
            return 1;
        }
        double readMs=chrono::duration<double,milli>(Solver::Clock::now()-solver.begin).count();
        if (!solver.solve()) {
            if(stats)cerr<<"mod_hits="<<solver.modHits<<" mod_rounds="<<solver.modRounds<<" mod_pairs="<<solver.modPairs
                         <<" bound_removed="<<solver.boundRemoved<<" stream_pairs="<<solver.streamPairs
                         <<" stream_complete="<<solver.streamComplete<<" small_nodes="<<solver.smallNodes<<" sample_queries="<<solver.sampleQueries
                         <<" core_tried="<<solver.coreTried<<" core_hits="<<solver.coreHits
                         <<" short_tried="<<solver.shortTried<<" short_hits="<<solver.shortHits
                         <<" simple_cuts="<<solver.simpleCuts<<" mod_resumes="<<solver.modResumes<<" mod_cursor="<<solver.modCursor
                         <<" extended_tried="<<solver.extendedTried<<'\n';
            // 启发式没找到解不等于题目无解；不输出超预算的伪答案。
            cerr << "Case #" << tc << ": heuristic failed to find a feasible solution\n";
            return 1;
        }
        if (stats)
            cerr << "Case #" << tc << ": bound_removed=" << solver.boundRemoved
                 << " residue_removed=" << solver.residueRemoved
                 << " mod_rounds=" << solver.modRounds << " mod_pairs=" << solver.modPairs
                 << " mod_hits=" << solver.modHits
                 << " mod_resumes=" << solver.modResumes << " mod_cursor=" << solver.modCursor
                 << " simple_cuts=" << solver.simpleCuts
                 << " pair_checks=" << solver.pairChecks << " pair_hits=" << solver.pairHits << " pair_ms=" << solver.pairMs
                 << " bounded_nodes=" << solver.boundedNodes << " bounded_cache_hits=" << solver.boundedCacheHits
                 << " price_cache_hits=" << solver.priceCacheHits
                 << " extra_rounds=" << solver.extraRounds << " extra_hits=" << solver.extraHits << " extra_ms=" << solver.extraMs
                 << " chain_tried=" << solver.chainTried << " chain_hits=" << solver.chainHits << " chain_ms=" << solver.chainMs
                 << " stream_pairs=" << solver.streamPairs << " stream_complete=" << solver.streamComplete
                 << " small_complete=" << solver.smallComplete << " small_nodes=" << solver.smallNodes
                 << " sample_queries=" << solver.sampleQueries
                 << " core_tried=" << solver.coreTried << " core_hits=" << solver.coreHits
                 << " beam_tried=" << solver.beamTried
                 << " beam_done=" << solver.beamDone << " beam_updates=" << solver.beamHit
                 << " beam_repairs=" << solver.beamRepair << " max_group=" << solver.beamGroup
                 << " partial_repairs=" << solver.beamProgress
                 << " stages=" << solver.stageCalls[0] << ',' << solver.stageCalls[1] << ',' << solver.stageCalls[2]
                 << " price_rounds=" << solver.priceRounds
                 << " price_removed=" << solver.priceRemoved << " price_fixed=" << solver.priceFixed
                 << " price_cut_ms=" << solver.priceCutMs
                 << " short_tried=" << solver.shortTried << " short_hits=" << solver.shortHits << " short_ms=" << solver.shortMs
                 << " first_feasible_ms=" << solver.firstMs
                 << " polish_rounds=" << solver.polishRounds << " polish_hits=" << solver.polishHits
                 << " polish_ms=" << solver.polishMs << " extended_tried=" << solver.extendedTried
                 << " beam_ms=" << solver.beamMs << '\n';
        // 拼成连续缓冲区再输出，避免十万行逐字段格式化。
        string output="Case #"+to_string(tc)+":\n";
        output.reserve(32*(size_t)solver.n);
        for (int i = 0; i < solver.n; ++i)
            output+=to_string(solver.obj[i].id)+' '+to_string(solver.obj[i].opt[solver.best.x[i]].id)+'\n';
        fwrite(output.data(),1,output.size(),stdout);fflush(stdout);
        if(stats)cerr<<"read_ms="<<readMs<<" case_ms="
                    <<chrono::duration<double,milli>(Solver::Clock::now()-solver.begin).count()<<'\n';
    }
    return 0;
}
#endif

#undef HYBRID_LIBRARY

OptimizationResult OptimizeCompressionStrategy(
    const std::vector<DataObject>& objects,
    std::int64_t storageCapacityBytes,
    std::int64_t compressTimeBudgetNs,
    const ObjectiveWeights& weights) {
    Solver solver;
    // 函数之外还要解析逐阶段输入、输出并释放容器，给整程序 2 秒限制留出余量。
    solver.searchLimit = 1600;
    solver.deadline = solver.begin + std::chrono::milliseconds(solver.searchLimit);
    solver.n = (int)objects.size();
    solver.capacity = storageCapacityBytes;
    solver.budget = compressTimeBudgetNs;
    solver.obj.resize(objects.size());
    solver.initial.resize(objects.size());

    // 按输入顺序转换候选；保留真实编号，不能把 OptionId 当作数组下标。
    // 保底组合独立保存，即使搜索提前结束也能返回一份完整可行结果。
    OptimizationResult fallback;
    fallback.decisions.reserve(objects.size());
    i128 fallbackSpace = 0, fallbackTime = 0;
    for (int i = 0; i < solver.n; ++i) {
        const auto& object = objects[i];
        auto& item = solver.obj[i];
        item.id = object.objectId;
        item.opt.reserve(object.options.size());
        bool gotFallback = false;
        for (const auto& candidate : object.options) {
            Option o;
            o.id = candidate.optionId;
            o.s = object.originalBytes;
            bool legal = candidate.stages.size() <= 2;
            int previous = -1;
            for (const auto& stage : candidate.stages) {
                int algorithm = (int)stage.algorithm;
                if (algorithm < 1 || algorithm > 3 || algorithm == previous
                    || stage.inputBytes != o.s || stage.inputBytes < 0
                    || stage.outputBytes < 0 || stage.compressTimeNs < 0
                    || stage.decompressTimeNs < 0) legal = false;
                previous = algorithm;
                o.s = stage.outputBytes;
                o.t += stage.compressTimeNs;
                o.d += stage.decompressTimeNs;
            }
            if (!legal || o.d > object.maxRestoreLatencyNs
                || o.s > solver.capacity || o.t > solver.budget) continue;
            // 从首项乘法起使用 128 位，避免大权重和高访问频率溢出。
            o.cost = (i128)weights.restore * object.priority * object.accessFrequency * o.d
                   + (i128)weights.compress * o.t + (i128)weights.storage * o.s;
            item.opt.push_back(o);
            if (candidate.optionId == object.fallbackOptionId) {
                solver.initial[i] = o;
                fallback.decisions.push_back({object.objectId, candidate.optionId});
                fallbackSpace += o.s;
                fallbackTime += o.t;
                gotFallback = true;
            }
        }
        if (!gotFallback) throw std::runtime_error("invalid fallback option");
    }
    // 正式输入保证成立。这里只检查接口调用前提，不把非法保底输出为合法答案。
    if (fallbackSpace > solver.capacity || fallbackTime > solver.budget)
        throw std::runtime_error("infeasible fallback combination");
    fallback.totalStoredBytes = (std::int64_t)fallbackSpace;
    fallback.totalCompressTimeNs = (std::int64_t)fallbackTime;
    if (!solver.prepare() || !solver.solve()) return fallback;

    // 最后重新求和再填接口统计字段，防止增量更新与最终决策不一致。
    const auto best = solver.evaluate(solver.best.x);
    if (!solver.feasible(best)) return fallback;
    OptimizationResult result;
    result.decisions.reserve(objects.size());
    for (int i = 0; i < solver.n; ++i)
        result.decisions.push_back({objects[i].objectId,
            (int)solver.obj[i].opt[best.x[i]].id});
    result.totalStoredBytes = (std::int64_t)best.s;
    result.totalCompressTimeNs = (std::int64_t)best.t;
    return result;
}

// ---- src/main.cpp ----
#include <iostream>
#include <cstdio>

// 大输入有数百万个整数，按块读取以减少逐字段格式化的开销。
// 不改变官方逐阶段输入格式，EOF 状态用于阻止输出不完整用例。
struct BufferedInput {
    char buffer[1 << 16];
    int position = 0, length = 0;
    bool good = true;
    int get() {
        if (position == length) {
            length = (int)std::fread(buffer, 1, sizeof(buffer), stdin);
            position = 0;
        }
        return position < length ? (unsigned char)buffer[position++] : EOF;
    }
    template<class T> BufferedInput& operator>>(T& value) {
        int c;
        do { c = get(); } while (c != EOF && c <= ' ');
        if (c == EOF) { good = false; value = 0; return *this; }
        bool negative = c == '-';
        if (negative) c = get();
        unsigned long long number = 0;
        while (c >= '0' && c <= '9') { number = number * 10 + c - '0'; c = get(); }
        value = negative ? -(T)number : (T)number;
        return *this;
    }
    explicit operator bool() const { return good; }
};

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    BufferedInput input;
    int q;
    if (!(input >> q)) return 1;
    for (int caseIndex = 1; caseIndex <= q; ++caseIndex) {
        int n;
        std::int64_t capacity, budget;
        ObjectiveWeights weights{};
        input >> n >> capacity >> budget
                 >> weights.restore >> weights.compress >> weights.storage;
        std::vector<DataObject> objects(n);
        for (auto& object : objects) {
            int type, optionCount;
            input >> object.objectId >> type >> object.originalBytes
                     >> object.accessFrequency >> object.priority
                     >> object.maxRestoreLatencyNs >> optionCount >> object.fallbackOptionId;
            object.dataType = static_cast<DataType>(type);
            object.options.resize(optionCount);
            for (auto& option : object.options) {
                int stageCount;
                input >> option.optionId >> stageCount;
                option.stages.resize(stageCount);
                for (auto& stage : option.stages) {
                    int algorithm;
                    input >> algorithm >> stage.inputBytes >> stage.outputBytes
                             >> stage.compressTimeNs >> stage.decompressTimeNs;
                    stage.algorithm = static_cast<AlgorithmType>(algorithm);
                }
            }
        }
        if (!input) return 1;
        const auto result = OptimizeCompressionStrategy(objects, capacity, budget, weights);
        std::cout << "Case #" << caseIndex << ":\n";
        for (const auto& decision : result.decisions)
            std::cout << decision.objectId << ' ' << decision.selectedOptionId << '\n';
    }
}
