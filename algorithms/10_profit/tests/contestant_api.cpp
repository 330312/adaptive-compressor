#include "../../../contestant_v1_2_r1/include/strategy.hpp"
#include "../../../contestant_v1_2_r1/include/metrics.hpp"
#include <algorithm>
#include <cassert>
#include <functional>
#include <iostream>
#include <random>
#include <tuple>
using namespace std;
using Key = tuple<Cost, Cost, Cost, Cost, vector<int>>;

// 小规模枚举独立核对接口结果，包括真实编号、资源总量和完整决胜顺序。
int main() {
    mt19937 rng(20261030);
    for (int trial = 0; trial < 150; ++trial) {
        int n = 1 + rng() % 6;
        vector<DataObject> objects(n);
        ObjectiveWeights w{(int)(rng() % 4), (int)(rng() % 4), 1};
        if (trial == 0) w = {1000000, 1000000, 1000000};
        int64_t cap = 0, budget = 0;
        for (int i = 0; i < n; ++i) {
            auto& o = objects[i];
            o.objectId = 500 - 17 * i;
            o.originalBytes = 100;
            o.accessFrequency = trial == 0 ? 1000000000 : rng() % 6;
            o.priority = trial == 0 ? 100 : 1 + rng() % 5;
            o.maxRestoreLatencyNs = trial == 0 ? 2000000000 : 12;
            o.options.push_back({91, {}});
            for (int j = 1; j <= 3; ++j) {
                CompressionOption p;
                p.optionId = 80 - j * 13;
                int64_t d = trial == 0 ? 1000000000 : rng() % 20;
                p.stages.push_back({(AlgorithmType)j, 100, 1 + (int64_t)(rng()%120),
                    (int64_t)(rng()%30), d});
                if (j == 3) p.stages.push_back({AlgorithmType::ALGORITHM_A,
                    p.stages[0].outputBytes, 1 + (int64_t)(rng()%80), 3, 0});
                o.options.push_back(p);
            }
            vector<int> valid;
            for (int j = 0; j < 4; ++j)
                if (GetMetrics(o, o.options[j], w).restoreNs <= o.maxRestoreLatencyNs)
                    valid.push_back(j);
            auto& safe = o.options[valid[rng()%valid.size()]];
            o.fallbackOptionId = safe.optionId;
            auto m = GetMetrics(o, safe, w);
            cap += m.storedBytes; budget += m.compressNs;
        }
        bool found = false;
        Key optimal;
        vector<int> ids;
        function<void(int, Cost, Cost, Cost, Cost)> dfs =
            [&](int i, Cost c, Cost s, Cost t, Cost d) {
                if (s > cap || t > budget) return;
                if (i == n) {
                    Key key{c,s,t,d,ids};
                    if (!found || key < optimal) optimal = key;
                    found = true; return;
                }
                for (const auto& p : objects[i].options) {
                    auto m = GetMetrics(objects[i], p, w);
                    if (m.restoreNs > objects[i].maxRestoreLatencyNs) continue;
                    ids.push_back(p.optionId);
                    dfs(i+1,c+m.cost,s+m.storedBytes,t+m.compressNs,d+m.restoreNs);
                    ids.pop_back();
                }
            };
        dfs(0,0,0,0,0);
        assert(found);
        auto result = OptimizeCompressionStrategy(objects, cap, budget, w);
        assert((int)result.decisions.size() == n);
        Cost c=0,s=0,t=0,d=0;
        ids.clear();
        for (int i = 0; i < n; ++i) {
            auto decision = result.decisions[i];
            assert(decision.objectId == objects[i].objectId);
            auto it = find_if(objects[i].options.begin(), objects[i].options.end(),
                [&](const CompressionOption& p){return p.optionId == decision.selectedOptionId;});
            assert(it != objects[i].options.end());
            auto m = GetMetrics(objects[i], *it, w);
            assert(m.restoreNs <= objects[i].maxRestoreLatencyNs);
            c+=m.cost;s+=m.storedBytes;t+=m.compressNs;d+=m.restoreNs;
            ids.push_back(decision.selectedOptionId);
        }
        assert(s <= cap && t <= budget);
        assert(s == result.totalStoredBytes && t == result.totalCompressTimeNs);
        assert((Key{c,s,t,d,ids} == optimal));
    }
    cout << "150 API calls match exhaustive optimum and resource totals\n";
}
