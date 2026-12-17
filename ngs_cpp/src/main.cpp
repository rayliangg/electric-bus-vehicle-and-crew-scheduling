// ngs_bdsp <run_dir> <size> <number> <limit_sec> <out.json> [--max-iter N] [--tabu-length T]
//          [--trace FILE] [--quiet]
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

#include "algorithm.hpp"
#include "data.hpp"

using namespace ngs;

namespace {

std::string pyfloat(double v) {
    char b[64];
    for (int p = 1; p <= 17; ++p) {
        std::snprintf(b, sizeof b, "%.*g", p, v);
        if (std::strtod(b, nullptr) == v) break;
    }
    std::string s(b);
    if (s.find_first_of(".eEn") == std::string::npos) s += ".0";
    return s;
}

std::string duties_json(const std::vector<std::vector<int>>& d) {
    std::string s = "[";
    for (size_t a = 0; a < d.size(); ++a) {
        if (a) s += ", ";
        s += "[";
        for (size_t b = 0; b < d[a].size(); ++b) {
            if (b) s += ", ";
            s += std::to_string(d[a][b]);
        }
        s += "]";
    }
    return s + "]";
}

std::string json_str(const std::string& x) {
    std::string s = "\"";
    for (char c : x) {
        if (c == '"' || c == '\\') s += '\\';
        s += c;
    }
    return s + "\"";
}

void usage() {
    std::fprintf(stderr,
                 "usage: ngs_bdsp <run_dir> <size> <number> <limit_sec> <out.json> "
                 "[--max-iter N] [--tabu-length T] [--trace FILE] [--quiet]\n");
    std::exit(2);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 6) usage();
    std::string workdir = argv[1], size = argv[2], number = argv[3], out = argv[5];
    double limit = std::strtod(argv[4], nullptr);
    TabuOptions opt;
    std::string trace_path;
    for (int a = 6; a < argc; ++a) {
        std::string k = argv[a];
        auto need = [&]() -> const char* {
            if (a + 1 >= argc) usage();
            return argv[++a];
        };
        if (k == "--max-iter") opt.max_iter = std::atoi(need());
        else if (k == "--tabu-length") opt.tabu_length = std::atoi(need());
        else if (k == "--trace") trace_path = need();
        else if (k == "--quiet") opt.verbose = false;
        else usage();
    }
    opt.time_limit = limit;

    using clk = std::chrono::steady_clock;
    Instance inst;
    try {
        inst = Instance::read_data(workdir + "/busdriver_instances", size, number);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error reading instance: %s\n", e.what());
        return 1;
    }

    auto t0 = clk::now();
    Solution init;
    try {
        init = construct(inst);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "construction failed: %s\n", e.what());
        return 1;
    }
    init.evaluate(inst);
    const long long construct_value = init.value;
    double construct_sec = std::chrono::duration<double>(clk::now() - t0).count();
    auto construct_duties = init.duties(inst);
    std::printf("construction %lld %zu duties\n", init.value, construct_duties.size());
    std::fflush(stdout);

    auto t1 = clk::now();
    auto elapsed = [&]() { return std::chrono::duration<double>(clk::now() - t1).count(); };
    TabuResult tr;
    try {
        tr = tabu_search(inst, init, opt, elapsed);
    } catch (const std::exception& e) {
        tr.ok = false;
        tr.error = e.what();
    }
    double tabu_sec = elapsed();

    std::string js = "{";
    js += "\"construct_value\": " + std::to_string(construct_value);
    js += ", \"construct_sec\": " + pyfloat(construct_sec);
    js += ", \"construct_duties\": " + duties_json(construct_duties);
    if (tr.ok) {
        js += ", \"tabu_value\": " + std::to_string(tr.best_value);
        js += ", \"tabu_duties\": " + duties_json(tr.best_duties);
    } else {
        js += ", \"tabu_error\": " + json_str(tr.error);
    }
    js += ", \"tabu_sec\": " + pyfloat(tabu_sec);
    js += ", \"tabu_iters\": " + std::to_string(tr.iters);
    js += "}";
    {
        std::ofstream f(out);
        if (!f) {
            std::fprintf(stderr, "cannot write %s\n", out.c_str());
            return 1;
        }
        f << js;
    }
    if (!trace_path.empty()) {
        std::ofstream f(trace_path);
        for (auto& r : tr.trace)
            f << r.iter << ' ' << r.value << ' ' << r.best << ' ' << r.leg_id << ' ' << r.from << ' ' << r.to
              << ' ' << (r.tabu ? 1 : 0) << '\n';
    }
    if (tr.ok)
        std::printf("tabu %lld iters %d sec %.1f\n", tr.best_value, tr.iters, tabu_sec);
    else
        std::printf("tabu None (%s) iters %d sec %.1f\n", tr.error.c_str(), tr.iters, tabu_sec);
    return 0;
}
