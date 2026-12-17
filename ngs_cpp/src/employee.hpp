#pragma once
#include <vector>

#include "data.hpp"

namespace ngs {

struct StateValue {
    long long objective = 0;
    long long hard = 0;
    long long total_time = 0;
};

StateValue evaluate_legs(const Instance& inst, const int* idx, int k);

struct Employee {
    std::vector<int> legs;
    long long objective = 0;
    StateValue state;

    void add(int leg);
    void remove(int leg);
    long long evaluate(const Instance& inst) {
        state = evaluate_legs(inst, legs.data(), static_cast<int>(legs.size()));
        objective = state.objective;
        return objective;
    }
};

}  // namespace ngs
