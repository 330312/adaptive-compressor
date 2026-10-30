#include "strategy.hpp"
#include <iostream>
#include <cstdio>

// 大输入有数百万个整数，按块读取以减少逐字段格式化的开销。
// 不改变官方逐阶段输入格式，EOF 状态用于阻止输出不完整用例。
struct BufferedInput {
    char buffer[1 << 16];
    int position = 0, length = 0;
    bool good = true;
    int get() {
        if (position == length) {
            length = (int)std::fread(buffer, 1, sizeof(buffer), stdin);
            position = 0;
        }
        return position < length ? (unsigned char)buffer[position++] : EOF;
    }
    template<class T> BufferedInput& operator>>(T& value) {
        int c;
        do { c = get(); } while (c != EOF && c <= ' ');
        if (c == EOF) { good = false; value = 0; return *this; }
        bool negative = c == '-';
        if (negative) c = get();
        unsigned long long number = 0;
        while (c >= '0' && c <= '9') { number = number * 10 + c - '0'; c = get(); }
        value = negative ? -(T)number : (T)number;
        return *this;
    }
    explicit operator bool() const { return good; }
};

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    BufferedInput input;
    int q;
    if (!(input >> q)) return 1;
    for (int caseIndex = 1; caseIndex <= q; ++caseIndex) {
        int n;
        std::int64_t capacity, budget;
        ObjectiveWeights weights{};
        input >> n >> capacity >> budget
                 >> weights.restore >> weights.compress >> weights.storage;
        std::vector<DataObject> objects(n);
        for (auto& object : objects) {
            int type, optionCount;
            input >> object.objectId >> type >> object.originalBytes
                     >> object.accessFrequency >> object.priority
                     >> object.maxRestoreLatencyNs >> optionCount >> object.fallbackOptionId;
            object.dataType = static_cast<DataType>(type);
            object.options.resize(optionCount);
            for (auto& option : object.options) {
                int stageCount;
                input >> option.optionId >> stageCount;
                option.stages.resize(stageCount);
                for (auto& stage : option.stages) {
                    int algorithm;
                    input >> algorithm >> stage.inputBytes >> stage.outputBytes
                             >> stage.compressTimeNs >> stage.decompressTimeNs;
                    stage.algorithm = static_cast<AlgorithmType>(algorithm);
                }
            }
        }
        if (!input) return 1;
        const auto result = OptimizeCompressionStrategy(objects, capacity, budget, weights);
        std::cout << "Case #" << caseIndex << ":\n";
        for (const auto& decision : result.decisions)
            std::cout << decision.objectId << ' ' << decision.selectedOptionId << '\n';
    }
}
