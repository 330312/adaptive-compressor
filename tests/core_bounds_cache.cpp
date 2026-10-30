// Independent generated problems only: no public inputs, answers, or metadata.
#define HYBRID_LIBRARY
#include "../algorithms/baseline_hybrid.cpp"
#include <cassert>

namespace {
using Clock = Solver::Clock;

Clock::time_point futureDeadline() { return Clock::now() + chrono::seconds(5); }

Solution enumerateCore(const Solver& solver, const vector<int>& group) {
    Solution expected = solver.best;
    vector<int> choices = solver.best.x;
    function<void(size_t)> visit = [&](size_t p) {
        if (p == group.size()) {
            auto candidate = solver.evaluate(choices);
            if (solver.feasible(candidate) && solver.better(candidate, expected))
                expected = candidate;
            return;
        }
        int i = group[p];
        for (int j = 0; j < (int)solver.obj[i].opt.size(); ++j) {
            choices[i] = j;
            visit(p + 1);
        }
    };
    visit(0);
    return expected;
}

void checkAnswer(const Solver& solver, const Solution& expected) {
    auto actual = solver.evaluate(solver.best.x);
    assert(solver.feasible(actual));
    assert(actual.x == expected.x);
    assert(actual.s == solver.best.s && actual.t == solver.best.t);
    assert(actual.cost == solver.best.cost && actual.d == solver.best.d);
}

// These mutations change the mathematical subproblem. A fresh search is required.
void expectFreshSearch(Solver& solver, const vector<int>& group) {
    auto expected = enumerateCore(solver, group);
    auto nodes = solver.boundedNodes;
    auto hits = solver.boundedCacheHits;
    assert(solver.improveBoundedCore(group, futureDeadline()));
    assert(solver.boundedNodes > nodes);
    assert(solver.boundedCacheHits == hits);
    checkAnswer(solver, expected);
}

Solver selectionFixture() {
    Solver solver;
    solver.n = 3;
    solver.obj.resize(3);
    for (int i = 0; i < 3; ++i) {
        Option a, b;
        a.id = 20 + i; a.s = a.t = 10; a.cost = 20; a.d = 5;
        b = a; b.id = 2 + i; b.cost = 10;
        solver.obj[i].opt = {a, b};
    }
    solver.capacity = solver.budget = 40;
    solver.best = solver.evaluate(vector<int>(3));
    solver.found = true;
    assert(solver.prepare());
    return solver;
}
} // namespace

int main() {
    mt19937 rng(704251);
    long long singleNodes = 0, multipleNodes = 0;
    int fewerNodes = 0, equalNodes = 0, moreNodes = 0;

    for (int trial = 0; trial < 800; ++trial) {
        Solver solver;
        solver.n = 4 + rng() % 6;
        solver.obj.resize(solver.n);
        vector<int> initial(solver.n), group(solver.n);
        iota(group.begin(), group.end(), 0);
        shuffle(group.begin(), group.end(), rng);
        group.resize(1 + rng() % min(6, solver.n - 1));
        i128 scale = trial % 4 == 0 ? 1000000000000LL : 1;
        i128 commonCost = trial % 5 == 0 ? i128(1) << 80 : 0;
        for (int i = 0; i < solver.n; ++i) {
            int count = 2 + rng() % 3;
            vector<int> ids(count);
            iota(ids.begin(), ids.end(), 0);
            shuffle(ids.begin(), ids.end(), rng);
            i128 sameCost = (rng() % 40) * scale + commonCost;
            for (int j = 0; j < count; ++j) {
                Option option;
                option.id = 100000 - i * 13 + ids[j] * 113;
                option.s = (1 + rng() % 40) * scale;
                option.t = (rng() % 40) * scale;
                option.d = (rng() % 5) * scale;
                option.cost = trial % 6 == 0 ? sameCost : (rng() % 60) * scale + commonCost;
                if (trial % 11 == 0) {
                    // Identical metrics force the final OptionId-vector comparison.
                    option.s = 20 * scale; option.t = 10 * scale;
                    option.d = 3 * scale; option.cost = sameCost;
                }
                solver.obj[i].opt.push_back(option);
            }
            initial[i] = rng() % count;
        }
        solver.best = solver.evaluate(initial);
        solver.capacity = solver.best.s + (rng() % 8) * scale;
        solver.budget = solver.best.t + (rng() % 8) * scale;
        solver.found = true;
        assert(solver.prepare());
        solver.guideS = (rng() % 40) / 10.L;
        solver.guideT = (rng() % 40) / 10.L;
        for (int j = 0; j < 4; ++j)
            solver.priceGuides.emplace_back(j, (rng() % 60) / 10.L, (rng() % 60) / 10.L);
        if (trial % 7 == 0) solver.priceGuides.emplace_back(10, 1e30L, 1e30L);

        auto expected = enumerateCore(solver, group);
        Solver single = solver;
        single.priceGuides.clear();
        assert(single.improveBoundedCore(group, futureDeadline()));
        checkAnswer(single, expected);
        assert(solver.improveBoundedCore(group, futureDeadline()));
        checkAnswer(solver, expected);
        singleNodes += single.boundedNodes;
        multipleNodes += solver.boundedNodes;
        fewerNodes += solver.boundedNodes < single.boundedNodes;
        equalNodes += solver.boundedNodes == single.boundedNodes;
        moreNodes += solver.boundedNodes > single.boundedNodes;

        // A completed search is reused regardless of the order of the group list.
        auto nodes = solver.boundedNodes;
        auto hits = solver.boundedCacheHits;
        reverse(group.begin(), group.end());
        assert(solver.improveBoundedCore(group, futureDeadline()));
        assert(solver.boundedCacheHits == hits + 1 && solver.boundedNodes == nodes);
        checkAnswer(solver, expected);

        // Different valid guidance does not invalidate a fully solved subproblem.
        solver.guideS = 10;
        solver.guideT = 0;
        solver.priceGuides.clear();
        assert(solver.improveBoundedCore(group, futureDeadline()));
        assert(solver.boundedNodes == nodes && solver.boundedCacheHits == hits + 2);
        auto saved = solver.best;
        assert(!solver.improveBoundedCore(group, Clock::now() - chrono::seconds(1)));
        assert(solver.best.x == saved.x && solver.boundedNodes == nodes);

        // A different residual resource budget must not reuse the completed result.
        solver.capacity += scale;
        expectFreshSearch(solver, group);

        // Recompute the incumbent after a metric mutation, keeping it internally valid.
        int object = group.front();
        int alternative = (solver.best.x[object] + 1) % solver.obj[object].opt.size();
        solver.obj[object].opt[alternative].cost += scale;
        solver.best = solver.evaluate(solver.best.x);
        expectFreshSearch(solver, group);

        // Resource changes of an unselected option also invalidate the cached key.
        alternative = (solver.best.x[object] + 1) % solver.obj[object].opt.size();
        solver.obj[object].opt[alternative].s += scale;
        expectFreshSearch(solver, group);
    }

    // A completed key for an optimal choice must not suppress improvements after reset.
    {
        auto solver = selectionFixture();
        vector<int> group{0, 2};
        expectFreshSearch(solver, group);
        auto optimal = solver.best;
        solver.best = solver.evaluate(vector<int>(solver.n));
        expectFreshSearch(solver, group);
        checkAnswer(solver, optimal);

        // Outside costs/restoration are constants for the local optimization.
        solver.obj[1].opt[solver.best.x[1]].cost += 123;
        solver.obj[1].opt[solver.best.x[1]].d += 4;
        solver.best = solver.evaluate(solver.best.x);
        auto expected = enumerateCore(solver, group);
        auto nodes = solver.boundedNodes, hits = (long long)solver.boundedCacheHits;
        assert(solver.improveBoundedCore(group, futureDeadline()));
        assert(solver.boundedNodes == nodes && solver.boundedCacheHits == hits + 1);
        checkAnswer(solver, expected);

        // Same cost and resources, changed restoration/identifier: complete tie rules matter.
        int other = 1 - solver.best.x[0];
        auto incumbent = solver.obj[0].opt[solver.best.x[0]];
        solver.obj[0].opt[other] = incumbent;
        solver.obj[0].opt[other].d = incumbent.d - 1;
        solver.obj[0].opt[other].id = 1;
        expectFreshSearch(solver, group);
    }

    // More than 100000 equal-bound nodes force interruption, not a completed cache entry.
    {
        Solver solver;
        solver.n = 20; solver.obj.resize(20);
        vector<int> group(20); iota(group.begin(), group.end(), 0);
        for (auto& object : solver.obj) {
            Option a, b;
            a.id = 2; a.s = a.t = a.cost = a.d = 1;
            b = a; b.id = 1;
            object.opt = {a, b};
        }
        solver.best = solver.evaluate(vector<int>(20));
        solver.capacity = solver.budget = 20;
        solver.found = true;
        assert(solver.prepare());
        assert(!solver.improveBoundedCore(group, futureDeadline()));
        auto nodes = solver.boundedNodes;
        assert(!solver.improveBoundedCore(group, futureDeadline()));
        assert(solver.boundedNodes > nodes && solver.boundedCacheHits == 0);
        nodes = solver.boundedNodes;
        assert(!solver.improveBoundedCore(group, Clock::now() - chrono::seconds(1)));
        assert(solver.boundedNodes == nodes && solver.boundedCacheHits == 0);
    }

    // Completion reporting distinguishes an elapsed call from a completed scan.
    {
        auto solver = selectionFixture();
        bool completed = true;
        assert(!solver.pruneByPrice(Clock::now() - chrono::seconds(1), &completed));
        assert(!completed);
        solver.pruneByPrice(futureDeadline(), &completed);
        assert(completed);
        solver.pruneAtPrice(futureDeadline(), 0, 0, &completed);
        assert(completed);
    }

    cerr << "800 random local cores match exhaustive complete-tie optima\n";
    cerr << "Cache reuse, invalidation, interrupted-search and completion checks passed\n";
    cerr << "Single-direction nodes=" << singleNodes << ", multiple-direction nodes=" << multipleNodes
         << "; fewer/equal/more=" << fewerNodes << '/' << equalNodes << '/' << moreNodes << '\n';
}
