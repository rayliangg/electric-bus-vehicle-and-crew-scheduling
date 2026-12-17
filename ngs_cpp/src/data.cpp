#include "data.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace ngs {

namespace {

std::vector<double> parse_row(const std::string& line_in) {
    std::string line = line_in;
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
    std::vector<double> out;
    if (line.empty()) return out;
    std::stringstream ss(line);
    std::string cell;
    while (std::getline(ss, cell, ',')) {
        std::string c;
        for (char ch : cell)
            if (ch != '"' && ch != ' ' && ch != '\t') c += ch;
        char* endp = nullptr;
        double v = std::strtod(c.c_str(), &endp);
        if (c.empty() || *endp != '\0') throw std::runtime_error("cannot parse number '" + cell + "'");
        out.push_back(v);
    }
    if (!line.empty() && line.back() == ',') out.push_back(0.0);
    return out;
}

// Python int(float): truncate toward zero
long long py_int(double v) { return static_cast<long long>(std::trunc(v)); }

std::ifstream open_or_die(const std::string& path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("cannot open " + path);
    return f;
}

}  // namespace

Instance Instance::read_data(const std::string& dir, const std::string& size, const std::string& number) {
    Instance inst;
    std::string base = dir + "/realistic_" + size + "_" + number;
    std::string line;

    {
        auto f = open_or_die(base + ".csv");
        std::getline(f, line);
        int line_counter = 1;
        while (std::getline(f, line)) {
            auto row = parse_row(line);
            if (row.empty()) continue;
            if (row.size() < 5) throw std::runtime_error("short row in legs csv");
            BusLeg b;
            b.id = line_counter;
            b.tour = py_int(row[0]);
            b.start = py_int(row[1]);
            b.end = py_int(row[2]);
            b.start_pos = static_cast<int>(py_int(row[3]));
            b.end_pos = static_cast<int>(py_int(row[4]));
            inst.legs.push_back(b);
            ++line_counter;
        }
        std::sort(inst.legs.begin(), inst.legs.end(), [](const BusLeg& a, const BusLeg& b) {
            return a.start < b.start || (a.start == b.start && a.id < b.id);
        });
    }
    {
        auto f = open_or_die(base + "_dist.csv");
        while (std::getline(f, line)) inst.distance_matrix.push_back(parse_row(line));
    }
    {
        auto f = open_or_die(base + "_extra.csv");
        std::vector<std::vector<double>> rows;
        while (std::getline(f, line)) {
            auto r = parse_row(line);
            rows.push_back(r);
            if (rows.size() == 2) break;
        }
        if (rows.size() < 2) throw std::runtime_error("extra csv needs two rows");
        for (double v : rows[0]) inst.start_work.push_back(py_int(v));
        for (double v : rows[1]) inst.end_work.push_back(py_int(v));
    }
    return inst;
}

}  // namespace ngs
