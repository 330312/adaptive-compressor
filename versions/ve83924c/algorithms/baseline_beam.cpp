#include <bits/stdc++.h>
using namespace std;

using ll = long long;
using i128 = __int128_t;
using ld = long double;

// 资源价格搜索 + 单点修复 + 从大到小的近似 DP（束搜索）。
// 编译：g++ -std=c++17 -O2 baseline_beam.cpp -o baseline_beam.exe
// --stats 输出搜索统计；--beam-ms 800 设置近似 DP 软预算，0 表示关闭。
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
    int beamLimit = 800, beamTried = 0, beamDone = 0, beamHit = 0, beamRepair = 0;
    int beamGroup = 0; // 完整处理过的最大组大小
    int beamProgress = 0; // 降低了超限程度，但尚未完全可行的次数
    array<int, 3> stageCalls{};
    double beamMs = 0;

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

    using Clock = chrono::steady_clock;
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
    using Pools = array<vector<Candidate>, 3>;

    // 每个阶段评分一次。对象不是仅按“能省多少”排名，还要计入实际超限、
    // 代价增加及对另一种紧张资源的需求。choice 只作为选组提示，不限制 DP。
    Pools buildPools(const Solution& a, int limit, const vector<int>* scope = nullptr) const {
        Pools pool;
        bool repairing = !feasible(a);
        ld oldV = violation(a.s, a.t);
        ld costUnit = max(1.0L, (ld)a.cost / max(1, n));
        ld unit = 1.0L / max(1, n);
        ld slackS = (ld)max((i128)0, capacity - a.s) / spaceScale;
        ld slackT = (ld)max((i128)0, budget - a.t) / timeScale;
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
                ld penalty = max(0.0L, dc) / costUnit;
                array<ld, 3> score{};
                if (repairing) {
                    ld gain = oldV - violation(a.s + o.s - old.s, a.t + o.t - old.t);
                    if (gain > 0) score[0] = gain / (1 + penalty);
                } else if (dc < 0) {
                    ld need = max(0.0L, ds - slackS) + max(0.0L, dt - slackT);
                    score[0] = (-dc / costUnit) / max(unit * 0.01L, need);
                }
                // 提供空间的替换若大量消耗时间，排名下降；提供时间同理。
                if (ds < 0) score[1] = -ds / (1 + penalty + max(0.0L, dt - slackT) / unit);
                if (dt < 0) score[2] = -dt / (1 + penalty + max(0.0L, ds - slackS) / unit);
                for (int j = 0; j < 3; ++j)
                    if (score[j] > bestMove[j].score) bestMove[j] = {score[j], i, k};
            }
            for (int j = 0; j < 3; ++j)
                if (bestMove[j].id >= 0) pool[j].push_back(bestMove[j]);
        }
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
        return pool;
    }

    vector<int> selectGroup(const Solution& a, const Pools& pool, const vector<int>& ids,
                            int limit, int round) const {
        if ((int)ids.size() <= limit) return ids;
        vector<int> group;
        vector<char> used(n);
        int randomCount = limit / 20; // 随机对象至多 5%，小组可以完全不随机
        int rankedLimit = limit - randomCount;
        i128 predictedS = a.s, predictedT = a.t;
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
        take(primary, limit / 2, true);

        // 根据目标替换的资源差值，估计需要什么配合者，而不是固定 1:1 抽取。
        ld needS = (ld)max((i128)0, predictedS - capacity) / spaceScale;
        ld needT = (ld)max((i128)0, predictedT - budget) / timeScale;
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

    void largeSearch() {
        if (beamLimit <= 0) return;
        auto begin = Clock::now(), end = begin + chrono::milliseconds(beamLimit);
        vector<int> ids;
        size_t m = 0;
        for (int i = 0; i < n; ++i) {
            m += obj[i].opt.size();
            if (obj[i].opt.size() > 1) ids.push_back(i);
        }
        if (ids.empty() || (!found && near.empty())) return;
        vector<Solution> starts = near;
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
                bool wasFeasible = feasible(work);
                beam(work, group, stageEnd, width);
                if (feasible(work) && (!found || better(work, best))) { best = work; found = true; }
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
        size_t m = 0;
        for (const auto& item : obj) m += item.opt.size();
        int rounds = max(40, min(80, (int)(8000000 / max((size_t)1, m))));
        for (int round = 0; round < rounds; ++round) {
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
        if (found) improve(best);
        largeSearch();
        if (!found) return false;
        // 输出前从候选重新求和，不依赖增量更新结果。
        best = evaluate(best.x);
        return feasible(best);
    }
};

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    bool stats = false;
    int beamLimit = 800;
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if (arg == "--stats") stats = true;
        else if (arg == "--beam-ms" && i + 1 < argc)
            beamLimit = max(0, min(60000, atoi(argv[++i])));
        else { cerr << "Usage: baseline_beam [--stats] [--beam-ms 800]\n"; return 1; }
    }
    int q;
    if (!(cin >> q)) return 0;
    for (int tc = 1; tc <= q; ++tc) {
        Solver solver;
        solver.beamLimit = beamLimit;
        if (!solver.read()) {
            cerr << "Case #" << tc << ": invalid input or no legal candidate\n";
            return 1;
        }
        if (!solver.solve()) {
            // 启发式没找到解不等于题目无解；不输出超预算的伪答案。
            cerr << "Case #" << tc << ": heuristic failed to find a feasible solution\n";
            return 1;
        }
        if (stats)
            cerr << "Case #" << tc << ": beam_tried=" << solver.beamTried
                 << " beam_done=" << solver.beamDone << " beam_updates=" << solver.beamHit
                 << " beam_repairs=" << solver.beamRepair << " max_group=" << solver.beamGroup
                 << " partial_repairs=" << solver.beamProgress
                 << " stages=" << solver.stageCalls[0] << ',' << solver.stageCalls[1] << ',' << solver.stageCalls[2]
                 << " beam_ms=" << solver.beamMs << '\n';
        cout << "Case #" << tc << ":\n";
        for (int i = 0; i < solver.n; ++i)
            cout << solver.obj[i].id << ' '
                 << solver.obj[i].opt[solver.best.x[i]].id << '\n';
    }
    return 0;
}
