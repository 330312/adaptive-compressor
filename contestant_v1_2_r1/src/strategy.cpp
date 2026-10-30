#include "strategy.hpp"
#include "metrics.hpp"

OptimizationResult OptimizeCompressionStrategy(
    const std::vector<DataObject>& objects,
    std::int64_t storageCapacityBytes,
    std::int64_t compressTimeBudgetNs,
    const ObjectiveWeights& weights) {
    // Replace this function with your optimizer. The initial solution is feasible.
    (void)storageCapacityBytes;
    (void)compressTimeBudgetNs;
    OptimizationResult result;
    result.decisions.reserve(objects.size());
    for (const auto& object : objects) {
        for (const auto& option : object.options) {
            if (option.optionId != object.fallbackOptionId) continue;
            const auto m = GetMetrics(object, option, weights);
            result.decisions.push_back({object.objectId, option.optionId});
            result.totalStoredBytes += m.storedBytes;
            result.totalCompressTimeNs += m.compressNs;
            break;
        }
    }
    return result;
}
