#include <bits/stdc++.h>
using namespace std;

using ll = long long;
using i128 = __int128_t;
using ld = long double;

// 原版构造可行解后，增加“小范围重选 + 稀疏分组背包 DP”。
// 编译：g++ -std=c++17 -O2 baseline_dp.cpp -o baseline_dp.exe
// 可选参数 --stats：向 stderr 输出 DP 尝试次数、完成次数、改进次数及耗时。
// 不依赖生成器的算法排序，也不保证所有紧预算实例都能找到可行解。
struct Option {
    ll id;
    i128 s = 0, t = 0, d = 0, cost = 0;
    ld value = 0, space = 0, time = 0; // 归一化后的搜索指标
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
    int n;
    i128 capacity, budget;
    ld spaceScale, timeScale;
    vector<Object> obj;
    Solution best;
    bool found = false;
    vector<Solution> near; // 最接近可行的三个不同组合
    int dpTried = 0, dpDone = 0, dpHit = 0;
    double dpMs = 0;

    // 目标相同后，依次比较空间、压缩时间、解压时间、方案编号。
    static bool lessOption(const Option& a, const Option& b) {
        return tie(a.cost, a.s, a.t, a.d, a.id)
             < tie(b.cost, b.s, b.t, b.d, b.id);
    }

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

    bool feasible(const Solution& a) const {
        return a.s <= capacity && a.t <= budget;
    }

    // V 只负责搜索方向；真正的预算检查始终用整数。
    ld violation(i128 s, i128 t) const {
        return (ld)max((i128)0, s - capacity) / spaceScale
             + (ld)max((i128)0, t - budget) / timeScale;
    }

    Solution evaluate(const vector<int>& x) const {
        Solution a;
        a.x = x;
        for (int i = 0; i < n; ++i) {
            const auto& o = obj[i].opt[x[i]];
            a.s += o.s; a.t += o.t; a.d += o.d; a.cost += o.cost;
        }
        return a;
    }

    void replace(Solution& a, int i, int j) const {
        const auto& old = obj[i].opt[a.x[i]];
        const auto& now = obj[i].opt[j];
        a.s += now.s - old.s;
        a.t += now.t - old.t;
        a.d += now.d - old.d;
        a.cost += now.cost - old.cost;
        a.x[i] = j;
    }

    void save(const Solution& a) {
        if (feasible(a)) {
            if (!found || better(a, best)) best = a;
            found = true;
            return;
        }
        for (const auto& b : near) if (a.x == b.x) return;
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
    Solution choose(int mode, ld ls = 0, ld lt = 0) const {
        vector<int> x(n, 0);
        for (int i = 0; i < n; ++i) {
            const auto& opt = obj[i].opt;
            auto score = [&](const Option& o) {
                return o.value + ls * o.space + lt * o.time;
            };
            // 保存当前最优分数，价格搜索中每个候选只计算一次。
            if (mode == 0) {
                ld lowest = score(opt[0]);
                for (int j = 1; j < (int)opt.size(); ++j) {
                    ld v = score(opt[j]);
                    if (v < lowest || (v == lowest && lessOption(opt[j], opt[x[i]]))) {
                        lowest = v;
                        x[i] = j;
                    }
                }
                continue;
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

    void repair(Solution& a) const {
        for (int pass = 0; pass < 4 && !feasible(a); ++pass) {
            bool changed = false;
            for (int i = 0; i < n; ++i) {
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

    void improve(Solution& a) const {
        for (int pass = 0; pass < 2; ++pass) {
            bool changed = false;
            for (int i = 0; i < n; ++i) {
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

    // 局部问题最多 8 个对象，直接保存选择，不另建复杂的路径恢复结构。
    struct State {
        i128 s = 0, t = 0, d = 0, cost = 0;
        array<int, 8> x{};
    };

    using Clock = chrono::steady_clock;

    // 返回 false 表示状态数或时间超限，直接放弃本次搜索，best 不变。
    // 返回 true 表示该组对象的全部必要状态都已处理，得到局部精确最优。
    bool localDP(vector<int> group, Clock::time_point end) {
        ++dpTried;
        sort(group.begin(), group.end()); // 保证局部编号决胜与输入顺序一致
        int k = (int)group.size();
        State old;
        for (int p = 0; p < k; ++p) {
            old.x[p] = best.x[group[p]];
            const auto& o = obj[group[p]].opt[old.x[p]];
            old.s += o.s; old.t += o.t; old.d += o.d; old.cost += o.cost;
        }
        // 固定组外对象，撤销组内对象，得到这次重选可使用的资源。
        i128 c = capacity - best.s + old.s;
        i128 b = budget - best.t + old.t;

        // 剩余对象各自的最小资源和最小代价，用于安全剪枝。
        // 三个下界可以来自不同候选；只用于排除不可能的状态。
        array<i128, 9> minS{}, minT{}, minCost{};
        for (int p = k - 1; p >= 0; --p) {
            const auto& opt = obj[group[p]].opt;
            i128 s = opt[0].s, t = opt[0].t, cost = opt[0].cost;
            for (const auto& o : opt) {
                s = min(s, o.s); t = min(t, o.t); cost = min(cost, o.cost);
            }
            minS[p] = minS[p + 1] + s;
            minT[p] = minT[p + 1] + t;
            minCost[p] = minCost[p + 1] + cost;
        }
        auto betterState = [&](const State& a, const State& z, int len) {
            auto ka = tie(a.cost, a.s, a.t, a.d);
            auto kz = tie(z.cost, z.s, z.t, z.d);
            if (ka != kz) return ka < kz;
            for (int p = 0; p < len; ++p) {
                ll x = obj[group[p]].opt[a.x[p]].id;
                ll y = obj[group[p]].opt[z.x[p]].id;
                if (x != y) return x < y;
            }
            return false;
        };

        const int LIMIT = 3000;
        vector<State> dp(1);
        for (int p = 0; p < k; ++p) {
            if (Clock::now() >= end) return false;
            vector<State> next;
            const auto& opt = obj[group[p]].opt;
            next.reserve(dp.size() * opt.size());
            for (const auto& a : dp) {
                for (int j = 0; j < (int)opt.size(); ++j) {
                    State z = a;
                    z.s += opt[j].s; z.t += opt[j].t;
                    z.d += opt[j].d; z.cost += opt[j].cost;
                    z.x[p] = j;
                    if (z.s + minS[p + 1] > c || z.t + minT[p + 1] > b) continue;
                    // 只需寻找不差于旧解的答案，保留等号以支持完整决胜。
                    if (z.cost + minCost[p + 1] > old.cost) continue;
                    next.push_back(z);
                }
            }
            // 相同 (s,t) 只保留 cost 最小、然后 d 最小、编号序列最小者。
            // 不做近似资源取整，也不使用复杂的多维支配查询。
            sort(next.begin(), next.end(), [&](const State& a, const State& z) {
                if (a.s != z.s) return a.s < z.s;
                if (a.t != z.t) return a.t < z.t;
                return betterState(a, z, p + 1);
            });
            dp.clear();
            for (const auto& z : next) {
                if (!dp.empty() && z.s == dp.back().s && z.t == dp.back().t) continue;
                dp.push_back(z);
                // 超限就退出，不截断状态后冒充精确结果。
                if ((int)dp.size() > LIMIT) return false;
            }
        }
        if (Clock::now() >= end || dp.empty()) return false;
        ++dpDone;
        State pick = old;
        for (const auto& a : dp) if (betterState(a, pick, k)) pick = a;
        if (betterState(pick, old, k)) {
            for (int p = 0; p < k; ++p) replace(best, group[p], pick.x[p]);
            ++dpHit;
        }
        return true;
    }

    void reselect() {
        auto begin = Clock::now();
        auto end = begin + chrono::milliseconds(200); // 局部搜索的软时间预算
        vector<int> ids;
        // 三类对象：有降代价潜力、能释放空间、能释放时间。
        // 同时选入“需要资源”和“提供资源”的对象，才可能形成有效交换。
        array<vector<pair<ld, int>>, 3> pool;
        for (int i = 0; i < n; ++i) {
            if (obj[i].opt.size() < 2) continue;
            ids.push_back(i);
            const auto& old = obj[i].opt[best.x[i]];
            array<ld, 3> gain{};
            for (const auto& o : obj[i].opt) {
                ld ds = (ld)(o.s - old.s) / spaceScale;
                ld dt = (ld)(o.t - old.t) / timeScale;
                ld dc = (ld)(o.cost - old.cost);
                // 选“单位新增资源能降多少代价”的对象作为改进目标。
                // 选“单位增加代价能释放多少资源”的对象作为配合者。
                // 只按收益绝对值排序，容易选到需要大量资源或极昂贵的替换。
                if (dc < 0)
                    gain[0] = max(gain[0], -dc / max(1e-30L, max(0.0L, ds) + max(0.0L, dt)));
                if (ds < 0) gain[1] = max(gain[1], -ds / max(1.0L, dc));
                if (dt < 0) gain[2] = max(gain[2], -dt / max(1.0L, dc));
            }
            for (int j = 0; j < 3; ++j)
                if (gain[j] > 0) pool[j].push_back({gain[j], i});
        }
        for (auto& v : pool) {
            // 每类只取前 64 个；无需对十万对象完整排序。
            if (v.size() > 64) {
                nth_element(v.begin(), v.begin() + 64, v.end(), greater<pair<ld, int>>());
                v.resize(64);
            }
            sort(v.begin(), v.end(), greater<pair<ld, int>>());
        }
        mt19937 rng(20261025);
        for (int round = 0; round < 16 && Clock::now() < end; ++round) {
            vector<int> group;
            auto add = [&](int i) {
                if (group.size() < 8 && find(group.begin(), group.end(), i) == group.end())
                    group.push_back(i);
            };
            if (ids.size() <= 8) group = ids;
            else {
                // 每次选 3 个降代价对象、2 个省空间对象、2 个省时间对象。
                // 后几轮也扩大随机探索比例，避免始终围绕少数高分对象。
                for (int j = 0; j < 3; ++j) {
                    int count = round < 8 ? (j == 0 ? 3 : 2) : 1;
                    for (int p = 0; p < count && !pool[j].empty(); ++p)
                        add(pool[j][(round * count + p) % pool[j].size()].second);
                }
                // 从不同对象中抽样补齐，不会因重复抽取陷入死循环。
                for (int p = 0; p < 32 && group.size() < 8; ++p)
                    add(ids[rng() % ids.size()]);
                int start = (int)(rng() % ids.size());
                for (int p = 0; p < (int)ids.size() && group.size() < 8; ++p)
                    add(ids[(start + p) % ids.size()]);
            }
            if (group.size() < 2) break;
            // 大组状态过多时缩成小组重试；每次 DP 都保留组内全部候选。
            while (group.size() >= 2 && Clock::now() < end) {
                if (localDP(group, end)) break;
                group.erase(group.begin() + (rng() % group.size()));
            }
            if (ids.size() <= 8 && group.size() == ids.size()) break;
        }
        dpMs = chrono::duration<double, milli>(Clock::now() - begin).count();
        // 多点替换后，重新尝试利用新释放的预算；只在 DP 确有改进时执行。
        if (dpHit) improve(best);
    }

    bool read() {
        ll c, b, wr, wc, ws;
        cin >> n >> c >> b >> wr >> wc >> ws;
        capacity = c; budget = b;
        spaceScale = max(1LL, c); timeScale = max(1LL, b);
        obj.resize(n);
        bool valid = true;
        for (auto& item : obj) {
            ll type, original, freq, priority, latency;
            int m;
            cin >> item.id >> type >> original >> freq >> priority >> latency >> m;
            for (int j = 0; j < m; ++j) {
                Option o;
                int stages, previous = -1;
                cin >> o.id >> stages;
                o.s = original;
                bool legal = stages >= 0 && stages <= 2;
                for (int k = 0; k < stages; ++k) {
                    ll alg, input, output, t, d;
                    cin >> alg >> input >> output >> t >> d;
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
            }
            if (item.opt.empty()) valid = false;
        }
        if (!cin || !valid) return false;

        // 减去每组最小代价不影响选择；按总代价变化范围统一缩放。
        // 相比按最大绝对代价缩放，这能消除各候选共有的大额常数。
        ld costScale = 0;
        for (const auto& item : obj) {
            i128 lo = item.opt[0].cost, hi = lo;
            for (const auto& o : item.opt) {
                lo = min(lo, o.cost); hi = max(hi, o.cost);
            }
            costScale += (ld)(hi - lo);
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

    bool solve() {
        Solution a = choose(1);
        save(a);
        // 无约束最优组合已经满足预算时，也就是完整决胜规则下的最优解。
        if (found) return true;
        save(choose(2));
        save(choose(3));

        ld ls = 0, lt = 0;
        for (int round = 0; round < 40; ++round) {
            a = choose(0, ls, lt);
            save(a);
            ld step = 1 / sqrtl((ld)round + 1);
            ld ds = (ld)(a.s - capacity) / spaceScale;
            ld dt = (ld)(a.t - budget) / timeScale;
            // 限制单轮涨幅，避免严重超限时价格突然跳得过远。
            ds = max((ld)-1, min((ld)1, ds));
            dt = max((ld)-1, min((ld)1, dt));
            ls = max((ld)0, ls + step * ds);
            lt = max((ld)0, lt + step * dt);
        }

        // 修复时不再修改 near，避免遍历容器时发生失效。
        for (auto& start : near) {
            repair(start);
            if (feasible(start) && (!found || better(start, best))) {
                best = start;
                found = true;
            }
        }
        if (!found) return false;
        improve(best);
        reselect();
        // 输出前从候选重新求和，不依赖增量更新结果。
        best = evaluate(best.x);
        return feasible(best);
    }
};

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    int q;
    if (!(cin >> q)) return 0;
    for (int tc = 1; tc <= q; ++tc) {
        Solver solver;
        if (!solver.read()) {
            cerr << "Case #" << tc << ": invalid input or no legal candidate\n";
            return 1;
        }
        if (!solver.solve()) {
            // 启发式没找到解不等于题目无解；不输出超预算的伪答案。
            cerr << "Case #" << tc << ": heuristic failed to find a feasible solution\n";
            return 1;
        }
        if (argc > 1 && string(argv[1]) == "--stats")
            cerr << "Case #" << tc << ": dp_tried=" << solver.dpTried
                 << " dp_done=" << solver.dpDone << " dp_updates=" << solver.dpHit
                 << " dp_ms=" << solver.dpMs << '\n';
        cout << "Case #" << tc << ":\n";
        for (int i = 0; i < solver.n; ++i)
            cout << solver.obj[i].id << ' '
                 << solver.obj[i].opt[solver.best.x[i]].id << '\n';
    }
    return 0;
}
