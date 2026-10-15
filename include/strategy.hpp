#pragma once
#include <chrono>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace compression {
using Int = __int128_t;
struct Option { long long id; Int size, time, restore, cost; };
struct Object { long long id; std::vector<Option> options; };
// All resource values are normalized here. Algorithms never depend on raw stages.
struct Instance { Int capacity, budget; std::vector<Object> objects; };
struct Solution {
    std::vector<int> choice; // index into the object's normalized options
    Int size=0, time=0, restore=0, cost=0;
};
struct Config {
    std::string method="auto";
    int iterations=48, repair_passes=4, pool_size=48;
    std::uint64_t node_limit=2000000;
    std::size_t state_limit=20000;
    int milliseconds=1000;
};
struct SearchResult { std::optional<Solution> best; bool complete=false; std::uint64_t work=0; };
class Deadline {
    std::chrono::steady_clock::time_point end_;
public:
    explicit Deadline(int ms):end_(std::chrono::steady_clock::now()+std::chrono::milliseconds(ms)){}
    bool expired() const { return std::chrono::steady_clock::now()>=end_; }
};
Int add(Int a, Int b); // checked nonnegative integer arithmetic; fail rather than wrap
Int mul(Int a, Int b);
std::string decimal(Int value);
std::vector<Instance> read_instances(std::istream& in);
Instance read_instance(std::istream& in);
void write_solution(std::ostream&, int case_id, const Instance&, const Solution&);
Solution evaluate(const Instance&, const std::vector<int>&);
bool feasible(const Instance&, const Solution&);
bool better(const Instance&, const Solution&, const Solution&);
void keep(const Instance&, const Solution&, std::optional<Solution>&);
void prune(Instance&); // preserves the full official tie order
SearchResult exact(const Instance&, const Config&, const Deadline&);
SearchResult pareto_dp(const Instance&, const Config&, const Deadline&);
SearchResult heuristic(const Instance&, const Config&, const Deadline&);
}
