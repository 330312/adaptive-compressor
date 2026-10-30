#pragma once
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
