#include "strategy.hpp"
#include "metrics.hpp"

// 共用当前 hybrid 实现，避免维护两份搜索代码。
// 此宏关闭独立程序的读入器和 main，只引入算法及其数据结构。
#define HYBRID_LIBRARY
#include "../../algorithms/baseline_hybrid.cpp"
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
