#include "strategy.hpp"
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
