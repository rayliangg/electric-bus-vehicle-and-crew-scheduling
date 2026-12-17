// Port of BDSP/solution.py and BDSP/algorithm.py
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "config.hpp"
#include "data.hpp"
#include "employee.hpp"

namespace ngs {

struct Solution {
    std::vector<Employee> employees;
    long long value = 0;

    long long evaluate(const Instance& inst);
    std::vector<std::vector<int>> duties(const Instance& inst) const;
};

Solution construct(const Instance& inst);

struct TabuOptions {
    int max_iter = MAX_ITER;      // loop runs while iter < max_iter (so max_iter-1 moves)
    double time_limit = 1e300;
    int tabu_length = TABU_LENGTH;
    bool verbose = true;
};

struct TraceRow {
    int iter;
    long long value;
    long long best;
    int leg_id;
    int from, to;
    bool tabu;
};

struct TabuResult {
    bool ok = true;                 // false = the original would raise (no non-tabu move available)
    std::string error;
    long long best_value = 0;
    std::vector<std::vector<int>> best_duties;
    int iters = 0;
    std::vector<TraceRow> trace;
};

TabuResult tabu_search(const Instance& inst, Solution& current, const TabuOptions& opt,
                       const std::function<double()>& elapsed);

}  // namespace ngs
