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

// ---- src/main.cpp ----
#include <iostream>

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    int q;
    if (!(std::cin >> q)) return 1;
    for (int caseIndex = 1; caseIndex <= q; ++caseIndex) {
        int n;
        std::int64_t capacity, budget;
        ObjectiveWeights weights{};
        std::cin >> n >> capacity >> budget
                 >> weights.restore >> weights.compress >> weights.storage;
        std::vector<DataObject> objects(n);
        for (auto& object : objects) {
            int type, optionCount;
            std::cin >> object.objectId >> type >> object.originalBytes
                     >> object.accessFrequency >> object.priority
                     >> object.maxRestoreLatencyNs >> optionCount >> object.fallbackOptionId;
            object.dataType = static_cast<DataType>(type);
            object.options.resize(optionCount);
            for (auto& option : object.options) {
                int stageCount;
                std::cin >> option.optionId >> stageCount;
                option.stages.resize(stageCount);
                for (auto& stage : option.stages) {
                    int algorithm;
                    std::cin >> algorithm >> stage.inputBytes >> stage.outputBytes
                             >> stage.compressTimeNs >> stage.decompressTimeNs;
                    stage.algorithm = static_cast<AlgorithmType>(algorithm);
                }
            }
        }
        if (!std::cin) return 1;
        const auto result = OptimizeCompressionStrategy(objects, capacity, budget, weights);
        std::cout << "Case #" << caseIndex << ":\n";
        for (const auto& decision : result.decisions)
            std::cout << decision.objectId << ' ' << decision.selectedOptionId << '\n';
    }
}
