// Port of BDSP/data.py. Legs are referred to by their rank when sorted by (start, id).
#pragma once
#include <string>
#include <vector>

namespace ngs {

struct BusLeg {
    int id;
    long long tour;
    long long start;
    long long end;
    int start_pos;
    int end_pos;
    long long drive() const { return end - start; }
};

struct Instance {
    std::vector<BusLeg> legs;
    std::vector<std::vector<double>> distance_matrix;  // kept as float, as in Python
    std::vector<long long> start_work;
    std::vector<long long> end_work;

    double passive_ride(int i, int j) const { return i == j ? 0.0 : distance_matrix[i][j]; }

    static Instance read_data(const std::string& dir, const std::string& size, const std::string& number);
};

}  // namespace ngs
