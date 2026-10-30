#pragma once
#include "strategy.hpp"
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
