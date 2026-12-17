// Port of BDSP/employee.py. Keep Python's int/float types and evaluation order: results must be identical.
#include "employee.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "config.hpp"

namespace ngs {

namespace {

inline double pmax(double a, double b) { return (b > a) ? b : a; }
inline double pmin(double a, double b) { return (b < a) ? b : a; }

struct Unpaid {
    double unpaid;
    bool break30, first15, center30;
};

Unpaid read_unpaid(const Instance& inst, const BusLeg* const* L, int k, long long start_shift,
                   long long end_shift) {
    const long long a = start_shift + 2 * 60;
    const long long b = end_shift - 2 * 60;
    Unpaid u{0.0, false, false, false};
    double unpaid = 0.0;
    for (int key = 0; key + 1 < k; ++key) {
        const BusLeg& li = *L[key];
        const BusLeg& lj = *L[key + 1];
        const double ride = inst.passive_ride(li.end_pos, lj.start_pos);
        const long long diff = lj.start - li.end;
        double diff_1;
        if ((double)diff - ride >= 180) diff_1 = 0;
        else diff_1 = (double)diff - ride;
        if (diff_1 >= 15 && li.end <= a + 6 * 60) u.first15 = true;
        if (diff_1 >= 30) u.break30 = true;
        double breakEnd30 = pmin((double)(b - 60), (double)lj.start - ride);
        double breakStart30 = (double)std::max(a + 60, li.end);
        if (breakEnd30 - breakStart30 >= 30) u.center30 = true;
        double breakEnd = pmin((double)b, (double)lj.start - ride);
        double breakStart = (double)std::max(a, li.end);
        if (breakEnd - breakStart >= 15) unpaid += breakEnd - breakStart;
    }
    if (!u.break30 || !u.first15) {
        u.unpaid = 0;
        return u;
    }
    if (u.center30) unpaid = pmin(unpaid, 90);
    else unpaid = pmin(unpaid, 60);
    u.unpaid = unpaid;
    return u;
}

double rest_penalty(const Instance& inst, const BusLeg* const* L, int k, double work_time, bool break30,
                    bool first15) {
    double rp = 0;
    double kk = 0;
    if (work_time < 6 * 60) return rp;
    if (!break30 || !first15) {
        kk = 0;
    } else {
        for (int t = 0; t + 1 < k; ++t) {
            const BusLeg& li = *L[t];
            const BusLeg& lj = *L[t + 1];
            const double r = inst.passive_ride(li.end_pos, lj.start_pos);
            const long long diff = lj.start - li.end;
            if ((double)diff - r >= 0) {
                if ((double)diff - r >= 3 * 60) {
                } else {
                    kk += (double)diff - r;
                }
            }
        }
    }
    if (kk < 30) rp = pmax(0, work_time - (6 * 60 - 1));
    else if (kk < 45) rp = pmax(0, work_time - 9 * 60);
    return rp;
}

long long drive_penalty(const BusLeg* const* L, int k) {
    long long penalty = 0;
    int b_20 = 0, b_15 = 0;
    long long dc = L[0]->drive();
    for (int t = 0; t + 1 < k; ++t) {
        const BusLeg& li = *L[t];
        const BusLeg& lj = *L[t + 1];
        const long long diff = lj.start - li.end;
        bool block = (diff >= 30) || (diff >= 20 && b_20 == 1) || (diff >= 15 && b_15 == 2);
        if (block) {
            dc = lj.drive();
            b_20 = 0;
            b_15 = 0;
        } else {
            dc += lj.drive();
            if (diff >= 20) b_20 = 1;
            if (diff >= 15) b_15 += 1;
        }
        if (dc >= 4 * 60) penalty += (dc - 4 * 60);
    }
    return penalty;
}

}  // namespace

StateValue evaluate_legs(const Instance& inst, const int* idx, int k) {
    StateValue sv;
    if (k == 0) return sv;

    const BusLeg* buf_small[64];
    std::vector<const BusLeg*> buf_big;
    const BusLeg** L = buf_small;
    if (k > 64) {
        buf_big.resize(k);
        L = buf_big.data();
    }
    for (int t = 0; t < k; ++t) L[t] = &inst.legs[idx[t]];

    double bus_penalty = 0;
    long long drive_time = 0, change = 0, split = 0, split_time = 0, ride = 0;
    const BusLeg& first = *L[0];
    const long long start_shift = first.start - inst.start_work[first.start_pos];
    const BusLeg& last = *L[k - 1];
    const long long end_shift = last.end + inst.end_work[last.end_pos];
    const long long total_time = end_shift - start_shift;
    for (int t = 0; t < k; ++t) drive_time += L[t]->drive();
    for (int key = 0; key + 1 < k; ++key) {
        const BusLeg& li = *L[key];
        const BusLeg& lj = *L[key + 1];
        const int i = li.end_pos;
        const int j = lj.start_pos;
        const long long r = static_cast<long long>(std::trunc(inst.passive_ride(i, j)));
        ride += r;
        const long long diff = lj.start - li.end;
        if (li.tour != lj.tour || li.end_pos != lj.start_pos) {
            const double dm = inst.distance_matrix[i][j];
            if ((double)diff - dm < 0) bus_penalty += -((double)diff - dm);
            else if (diff <= 0) bus_penalty -= (double)diff;
            if (li.tour != lj.tour) change += 1;
            if (diff - r >= 180) {
                split += 1;
                split_time += diff - r;
            }
        }
    }
    Unpaid u = read_unpaid(inst, L, k, start_shift, end_shift);
    const double work_time = (double)total_time - u.unpaid - (double)split_time;
    const long long dpen = drive_penalty(L, k);
    const double rpen = rest_penalty(inst, L, k, work_time, u.break30, u.first15);

    double s0 = 0, s1 = 0;
    s0 += 1000 * bus_penalty;
    s0 += 1000.0 * (double)std::max<long long>(drive_time - EMPLOYEE_D_MAX, 0);
    s0 += 1000.0 * (double)std::max<long long>(total_time - EMPLOYEE_T_MAX, 0);
    s1 += 1.0 * (double)total_time;
    s1 += 30.0 * (double)change;
    s1 += 1.0 * (double)ride;
    s0 += 1000.0 * (double)dpen;
    s0 += 1000 * rpen;
    s0 += 1000 * pmax(work_time - EMPLOYEE_W_MAX, 0);
    s1 += 2 * work_time;
    s1 += 2 * pmax(EMPLOYEE_W_MIN - work_time, 0);
    s1 += 180.0 * (double)split;
    const long long hard = static_cast<long long>(s0);  // int() truncates toward zero
    const long long soft = static_cast<long long>(s1);
    sv.hard = hard;
    sv.objective = hard + soft;
    sv.total_time = total_time;
    return sv;
}

void Employee::add(int leg) {
    auto it = std::lower_bound(legs.begin(), legs.end(), leg);
    legs.insert(it, leg);
}

void Employee::remove(int leg) {
    auto it = std::lower_bound(legs.begin(), legs.end(), leg);
    if (it == legs.end() || *it != leg) throw std::runtime_error("ValueError: leg not in employee");
    legs.erase(it);
}

}  // namespace ngs
