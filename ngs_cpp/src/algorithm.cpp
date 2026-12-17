#include "algorithm.hpp"

#include <algorithm>
#include <climits>
#include <cstdio>

namespace ngs {

long long Solution::evaluate(const Instance& inst) {
    value = 0;
    for (auto& e : employees) value += e.evaluate(inst);
    return value;
}

std::vector<std::vector<int>> Solution::duties(const Instance& inst) const {
    std::vector<std::vector<int>> out;
    for (const auto& e : employees) {
        if (e.legs.empty()) continue;
        std::vector<int> d;
        for (int l : e.legs) d.push_back(inst.legs[l].id);
        out.push_back(d);
    }
    return out;
}

namespace {

Employee& best_employee(const Instance& inst, std::vector<Employee>& list, int leg) {
    long long best_objective = 999999999;
    long long best_key = -1;
    const long long m = static_cast<long long>(list.size());
    std::vector<long long> evaluation(list.size());
    for (long long key = 0; key < m; ++key) {
        Employee& e = list[key];
        e.add(leg);
        evaluation[key] = e.evaluate(inst);
        e.remove(leg);
        e.objective = e.evaluate(inst);
    }
    for (long long key = 0; key < m; ++key) {
        if (evaluation[key] < best_objective) {
            best_key = key;
            best_objective = evaluation[key];
        }
    }
    if (best_key < 0) return list.back();  // listOfEmployees[-1]
    return list[best_key];
}

}  // namespace

Solution construct(const Instance& inst) {
    const int L = static_cast<int>(inst.legs.size());
    std::vector<int> unassigned(L);
    for (int t = 0; t < L; ++t) unassigned[t] = t;
    auto erase_leg = [&](int leg) {
        for (size_t p = 0; p < unassigned.size(); ++p)
            if (unassigned[p] == leg) {
                unassigned.erase(unassigned.begin() + p);
                return;
            }
    };

    std::vector<Employee> temp(L);

    while (!unassigned.empty()) {
        const int leg = unassigned[0];
        Employee& employee = best_employee(inst, temp, leg);
        employee.add(leg);
        employee.evaluate(inst);
        erase_leg(leg);
        while (true) {
            int next_leg = -1;
            for (int l : unassigned)
                if (inst.legs[l].tour == inst.legs[leg].tour) {
                    next_leg = l;
                    break;
                }
            if (next_leg < 0) break;
            employee.add(next_leg);
            employee.evaluate(inst);
            if (employee.state.hard == 0) {
                erase_leg(next_leg);
            } else {
                employee.remove(next_leg);
                // the original writes `employee.evaluate` without (): no re-evaluation
                break;
            }
        }
    }

    Solution sol;
    int k = 0;
    // the original raises IndexError when k == L (every leg has its own employee); here the loop just stops.
    // None of the instances reaches this.
    while (k < L) {
        if (!(temp[k].state.total_time > 0)) break;
        sol.employees.push_back(temp[k]);
        ++k;
    }
    return sol;
}

// Every move is evaluated in full, as in the original: both employees are scored again.
// The original moves the leg and moves it back; here the two leg lists are built on the side.
TabuResult tabu_search(const Instance& inst, Solution& cur, const TabuOptions& opt,
                       const std::function<double()>& elapsed) {
    if (opt.verbose) {
        std::printf("\n*******************************\n");
        std::printf("*   TABU SEARCH (EXHAUSTIVE)  *\n");
        std::printf("*******************************\n");
    }
    TabuResult res;
    const int n = static_cast<int>(cur.employees.size());
    const int L = static_cast<int>(inst.legs.size());

    std::vector<std::vector<int>> best_assign;
    auto snapshot = [&]() {
        best_assign.clear();
        for (auto& e : cur.employees) best_assign.push_back(e.legs);
    };
    snapshot();
    long long best_objective = cur.value;

    std::vector<int> tabu(static_cast<size_t>(n) * L, -opt.tabu_length);

    auto execute_move = [&](int i, int j, int leg) {
        Employee& ei = cur.employees[i];
        Employee& ej = cur.employees[j];
        ei.remove(leg);
        ej.add(leg);
        long long change = -(ei.objective + ej.objective);
        change += ei.evaluate(inst);
        change += ej.evaluate(inst);
        cur.value += change;
    };

    const long long BIG = LLONG_MAX;  // stands for 10**20
    std::vector<int> without, with;
    without.reserve(L + 1);
    with.reserve(L + 1);
    int iter = 1;
    while (true) {
        res.iters = iter;
        if (!(iter < opt.max_iter && elapsed() < opt.time_limit)) break;

        // same order as the original loops; a later move replaces the best only if strictly better
        long long best_NT = BIG, best_T = BIG;
        int nt_i = -1, nt_j = -1, nt_leg = -1;
        int t_i = -1, t_j = -1, t_leg = -1;
        for (int i = 0; i < n; ++i) {
            const std::vector<int>& li = cur.employees[i].legs;
            const long long oi = cur.employees[i].objective;
            for (int leg : li) {
                for (int j = 0; j < n; ++j) {
                    if (j == i) continue;
                    const std::vector<int>& lj = cur.employees[j].legs;
                    without.clear();
                    for (int l : li)
                        if (l != leg) without.push_back(l);
                    const auto pos = std::lower_bound(lj.begin(), lj.end(), leg);
                    with.assign(lj.begin(), pos);
                    with.push_back(leg);
                    with.insert(with.end(), pos, lj.end());
                    long long change = -(oi + cur.employees[j].objective);
                    change += evaluate_legs(inst, without.data(), static_cast<int>(without.size())).objective;
                    change += evaluate_legs(inst, with.data(), static_cast<int>(with.size())).objective;
                    const long long current_eval = cur.value + change;
                    if (iter - tabu[static_cast<size_t>(j) * L + leg] > opt.tabu_length) {
                        if (current_eval < best_NT) {
                            best_NT = current_eval;
                            nt_i = i; nt_j = j; nt_leg = leg;
                        }
                    } else {
                        if (current_eval < best_T) {
                            best_T = current_eval;
                            t_i = i; t_j = j; t_leg = leg;
                        }
                    }
                }
            }
        }
        TraceRow tr{};
        tr.iter = iter;
        if (best_T < std::min(best_NT, best_objective)) {
            tabu[static_cast<size_t>(t_i) * L + t_leg] = iter;
            execute_move(t_i, t_j, t_leg);
            if (best_T < best_objective) {
                snapshot();
                best_objective = best_T;
                if (opt.verbose) std::printf("Best Solution (Tabu)= %lld\n", best_objective);
            }
            tr.leg_id = inst.legs[t_leg].id; tr.from = t_i + 1; tr.to = t_j + 1; tr.tabu = true;
        } else {
            if (nt_i < 0) {  // best_nontabu_move == [] -> best_nontabu_move[0] raises
                res.ok = false;
                res.error = "IndexError('list index out of range')";
                return res;
            }
            tabu[static_cast<size_t>(nt_i) * L + nt_leg] = iter;
            execute_move(nt_i, nt_j, nt_leg);
            if (best_NT < best_objective) {
                snapshot();
                best_objective = best_NT;
                if (opt.verbose) std::printf("Best Solution (NonTabu) = %lld\n", best_objective);
            }
            tr.leg_id = inst.legs[nt_leg].id; tr.from = nt_i + 1; tr.to = nt_j + 1; tr.tabu = false;
        }
        tr.value = cur.value;
        tr.best = best_objective;
        res.trace.push_back(tr);
        ++iter;
    }

    res.best_value = best_objective;
    for (auto& legs : best_assign) {
        if (legs.empty()) continue;
        std::vector<int> d;
        for (int l : legs) d.push_back(inst.legs[l].id);
        res.best_duties.push_back(d);
    }
    return res;
}

}  // namespace ngs
