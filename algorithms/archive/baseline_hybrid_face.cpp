#include <bits/stdc++.h>
using namespace std;

using ll = long long;
using i128 = __int128_t;
using ld = long double;

// 小规模精确搜索 + 资源等式识别 + 折半枚举补差 + 通用近似搜索。
// 编译：g++ -std=c++17 -O2 baseline_hybrid.cpp -o baseline_hybrid.exe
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
    bool face = false, smallComplete = false;
    i128 faceA = 0, faceB = 0;
    long long smallNodes = 0;
    int bridgeTried = 0, bridgeHits = 0;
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

    static i128 gcd128(i128 a, i128 b) {
        while (b) { i128 r = a % b; a = b; b = r; }
        return a;
    }

    // 从候选资源差值推测正整数斜率，再用全部对象做整数验证。
    // 若 Σ min(a*s+b*t) == a*C+b*B，则每个可行解必须逐组取等号。
    // 这时两项总预算必须同时取满，问题变成精确凑总时间。
    bool detectFace() {
        map<pair<i128, i128>, int> count;
        for (int i = 0; i < min(n, 64); ++i)
            for (const auto& x : obj[i].opt) for (const auto& y : obj[i].opt) {
                i128 ds = x.s - y.s, dt = y.t - x.t;
                if (ds <= 0 || dt <= 0) continue;
                i128 g = gcd128(ds, dt), a = dt / g, b = ds / g;
                if (a <= 1000000 && b <= 1000000) ++count[{a, b}];
            }
        vector<pair<int, pair<i128, i128>>> slopes;
        for (const auto& x : count) slopes.push_back({x.second, x.first});
        sort(slopes.rbegin(), slopes.rend());
        for (int z = 0; z < min(3, (int)slopes.size()); ++z) {
            auto [a, b] = slopes[z].second;
            i128 sum = 0;
            for (const auto& item : obj) {
                i128 low = a * item.opt[0].s + b * item.opt[0].t;
                for (const auto& o : item.opt) low = min(low, a * o.s + b * o.t);
                sum += low;
            }
            if (sum != a * capacity + b * budget) continue;
            for (auto& item : obj) {
                i128 low = a * item.opt[0].s + b * item.opt[0].t;
                for (const auto& o : item.opt) low = min(low, a * o.s + b * o.t);
                vector<Option> kept;
                for (const auto& o : item.opt) if (a * o.s + b * o.t == low) kept.push_back(o);
                item.opt = move(kept); // 有等式证明才删除，不能凭浮点接近删除
            }
            face = true; faceA = a; faceB = b;
            return true;
        }
        return false;
    }

    // 小规模 DFS：不离散化资源。完整搜完才标记 smallComplete。
    // N=20、每组10项仍可能很难，因此同时限制节点和时间。
    void exactSmall() {
        vector<i128> s(n + 1), t(n + 1), c(n + 1), d(n + 1);
        vector<vector<int>> order(n);
        for (int i = n - 1; i >= 0; --i) {
            const auto& opt = obj[i].opt;
            i128 ms = opt[0].s, mt = opt[0].t, mc = opt[0].cost, md = opt[0].d;
            for (const auto& o : opt) { ms = min(ms,o.s); mt = min(mt,o.t); mc = min(mc,o.cost); md = min(md,o.d); }
            s[i]=s[i+1]+ms; t[i]=t[i+1]+mt; c[i]=c[i+1]+mc; d[i]=d[i+1]+md;
            order[i].resize(opt.size()); iota(order[i].begin(),order[i].end(),0);
            sort(order[i].begin(),order[i].end(),[&](int x,int y){return lessOption(opt[x],opt[y]);});
        }
        auto end = Clock::now() + chrono::milliseconds(500);
        bool stopped = false;
        Solution cur; cur.x.resize(n);
        function<void(int)> dfs = [&](int i) {
            if (stopped) return;
            ++smallNodes;
            if (smallNodes > 3000000 || ((smallNodes & 1023) == 0 && Clock::now() >= end)) { stopped=true; return; }
            if (cur.s+s[i]>capacity || cur.t+t[i]>budget) return;
            if (found && make_tuple(cur.cost+c[i],cur.s+s[i],cur.t+t[i],cur.d+d[i])
                       > tie(best.cost,best.s,best.t,best.d)) return;
            if (i == n) { if (!found || better(cur,best)) best=cur; found=true; return; }
            for (int j : order[i]) {
                const auto& o=obj[i].opt[j];cur.x[i]=j;
                cur.s+=o.s;cur.t+=o.t;cur.d+=o.d;cur.cost+=o.cost;
                dfs(i+1);
                cur.s-=o.s;cur.t-=o.t;cur.d-=o.d;cur.cost-=o.cost;
                if(stopped)break;
            }
        };
        dfs(0); smallComplete = !stopped;
    }

    struct Half { i128 t, cost, d; uint64_t code; };

    // 折半枚举精确补差：左、右分别列出所有时间，排序后双指针找精确和。
    // 资源完全用整数，不再把附近但不同的时间合到同一个桶。
    bool bridge(Solution& start, vector<int> group, Clock::time_point end) {
        ++bridgeTried;
        sort(group.begin(), group.end());
        int k=group.size(), mid=k/2;
        if(k==0 || k>20) return false;
        size_t leftCount=1,rightCount=1;
        for(int p=0;p<k;++p){
            size_t& count=p<mid?leftCount:rightCount;
            count*=obj[group[p]].opt.size();
            if(count>500000)return false; // 枚举超限就不做，不截断后声称精确
        }
        i128 target=budget-start.t;
        vector<vector<int>> choices(k);
        for(int p=0;p<k;++p){
            const auto& opt=obj[group[p]].opt;
            target+=opt[start.x[group[p]]].t;
            choices[p].resize(opt.size());iota(choices[p].begin(),choices[p].end(),0);
            sort(choices[p].begin(),choices[p].end(),[&](int x,int y){return opt[x].id<opt[y].id;});
        }
        if(target<0)return false;
        auto enumerate=[&](int lo,int hi,vector<Half>& v){
            function<void(int,Half)> dfs=[&](int p,Half h){
                if(h.t>target)return;
                if(p==hi){v.push_back(h);return;}
                for(int j=0;j<(int)choices[p].size();++j){
                    const auto&o=obj[group[p]].opt[choices[p][j]];
                    dfs(p+1,{h.t+o.t,h.cost+o.cost,h.d+o.d,(h.code<<4)|uint64_t(j)});
                }
            };
            dfs(lo,{0,0,0,0});
            sort(v.begin(),v.end(),[](const Half&x,const Half&y){return tie(x.t,x.cost,x.d,x.code)<tie(y.t,y.cost,y.d,y.code);});
            v.erase(unique(v.begin(),v.end(),[](const Half&x,const Half&y){return x.t==y.t;}),v.end());
        };
        vector<Half> left,right;left.reserve(leftCount);right.reserve(rightCount);
        enumerate(0,mid,left);if(Clock::now()>=end)return false;
        enumerate(mid,k,right);if(Clock::now()>=end)return false;
        int li=-1,ri=-1;
        size_t i=0,j=right.size();
        while(i<left.size()&&j){
            const auto&x=left[i];const auto&y=right[j-1];i128 sum=x.t+y.t;
            if(sum<target){++i;continue;}if(sum>target){--j;continue;}
            if(li<0 || make_tuple(x.cost+y.cost,x.d+y.d,x.code,y.code)
                     < make_tuple(left[li].cost+right[ri].cost,left[li].d+right[ri].d,left[li].code,right[ri].code)){li=i;ri=j-1;}
            ++i;--j;
        }
        if(li<0)return false;
        vector<int>x=start.x;
        auto decode=[&](uint64_t code,int lo,int hi){for(int p=hi-1;p>=lo;--p){x[group[p]]=choices[p][code&15];code>>=4;}};
        decode(left[li].code,0,mid);decode(right[ri].code,mid,k);
        auto result=evaluate(x);
        if(!feasible(result))return false;
        if(!feasible(start)||better(result,start)){start=move(result);++bridgeHits;}
        if(!found||better(start,best)){best=start;found=true;}
        return true;
    }

    void solveFace() {
        auto end=Clock::now()+chrono::milliseconds(4000);
        Solution cur=choose(1);
        auto distance=[&](const Solution&a){return a.t>budget?a.t-budget:budget-a.t;};
        auto priced=[&](ld price){
            vector<int>x(n);
            for(int i=0;i<n;++i)for(int j=1;j<(int)obj[i].opt.size();++j){
                const auto&a=obj[i].opt[j];const auto&b=obj[i].opt[x[i]];
                ld va=(ld)a.cost+price*(ld)a.t,vb=(ld)b.cost+price*(ld)b.t;
                if(va<vb||(va==vb&&lessOption(a,b)))x[i]=j;
            }
            return evaluate(x);
        };
        ld scale=1;
        i128 costRange=0,timeRange=0;
        for(const auto&item:obj){i128 lc=item.opt[0].cost,hc=lc,lt=item.opt[0].t,ht=lt;for(const auto&o:item.opt){lc=min(lc,o.cost);hc=max(hc,o.cost);lt=min(lt,o.t);ht=max(ht,o.t);}costRange+=hc-lc;timeRange+=ht-lt;}
        if(timeRange)scale=max(1e-20L,(ld)costRange/(ld)timeRange);
        ld low=-scale,high=scale;
        for(int r=0;r<12&&Clock::now()<end;++r){auto a=priced(low);auto b=priced(high);if(a.t>=budget&&b.t<=budget)break;low*=4;high*=4;}
        for(int r=0;r<24&&Clock::now()<end;++r){
            ld mid=(low+high)/2;auto a=priced(mid);
            if(distance(a)<distance(cur))cur=a;
            if(a.t>budget)low=mid;else high=mid;
        }
        // 把总代价较好的构造拉到目标时间附近。之后用精确补差解决最后的整数缺口。
        for(int pass=0;pass<3;++pass)for(int i=0;i<n;++i){
            int pick=cur.x[i];i128 gap=distance(cur);
            for(int j=0;j<(int)obj[i].opt.size();++j){i128 t=cur.t+obj[i].opt[j].t-obj[i].opt[cur.x[i]].t; i128 d=t>budget?t-budget:budget-t;if(d<gap){gap=d;pick=j;}}
            if(pick!=cur.x[i])replace(cur,i,pick);
        }
        if(feasible(cur)){if(!found||better(cur,best))best=cur;found=true;}
        vector<int>ids;for(int i=0;i<n;++i)if(obj[i].opt.size()>1)ids.push_back(i);
        mt19937 rng(20261025);
        // 若全部对象能折半枚举，直接精确求整个实例；否则搜索小核心。
        if(n<=20&&Clock::now()<end&&bridge(cur,ids,end)){smallComplete=true;return;}
        for(int r=0;r<12&&Clock::now()<end&&!ids.empty();++r){
            shuffle(ids.begin(),ids.end(),rng);
            vector<int>group(ids.begin(),ids.begin()+min(20,(int)ids.size()));
            while(!group.empty()&&Clock::now()<end){
                size_t a=1,b=1;for(int p=0;p<(int)group.size();++p)(p<(int)group.size()/2?a:b)*=obj[group[p]].opt.size();
                if(a<=500000&&b<=500000){bridge(cur,group,end);break;}
                group.pop_back();
            }
        }
    }

    bool solve() {
        detectFace();
        if(face)solveFace();
        if(n<=20){if(!smallComplete)exactSmall();if(found&&(smallComplete||face)){best=evaluate(best.x);return feasible(best);}}
        if(face&&found){best=evaluate(best.x);return feasible(best);}
        return solveBase();
    }

    bool solveBase() {
        Solution a = choose(1);
        save(a);
        // 无约束最优组合已经满足预算时，也就是完整决胜规则下的最优解。
        if (feasible(a)) return true;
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
        else { cerr << "Usage: baseline_hybrid [--stats] [--beam-ms 800]\n"; return 1; }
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
            cerr << "Case #" << tc << ": face=" << solver.face
                 << " small_complete=" << solver.smallComplete << " small_nodes=" << solver.smallNodes
                 << " bridge_tried=" << solver.bridgeTried << " bridge_hits=" << solver.bridgeHits
                 << " beam_tried=" << solver.beamTried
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
