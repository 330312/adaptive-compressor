#include <bits/stdc++.h>
using namespace std;

using ll = long long;
using i128 = __int128_t;
using ld = long double;

// 通用启发式：资源价格选择 + 单点修复 + 单点改进。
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
        // 输出前从候选重新求和，不依赖增量更新结果。
        best = evaluate(best.x);
        return feasible(best);
    }
};

int main() {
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
        cout << "Case #" << tc << ":\n";
        for (int i = 0; i < solver.n; ++i)
            cout << solver.obj[i].id << ' '
                 << solver.obj[i].opt[solver.best.x[i]].id << '\n';
    }
    return 0;
}
