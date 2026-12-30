// analytics_common.hpp - the numeric kernels used by BOTH programs, so that the
// sequential and MPI versions run the same code and the comparison is fair.
// Role: Algorithm Developer (Member 2 - Zikri)
#pragma once
#include "../Aiman/include/dataset.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <utility>

struct Options {
    std::string source;           // number of rows, or a dataset file made by Aiman's tool
    int         window = 100;     // moving-average window
    int         bins   = 20;      // histogram bins
    std::string outDir = "results";
};

inline Options parseOptions(int argc, char** argv) {
    if (argc < 2)
        throw std::runtime_error("usage: <program> <rows | file.bin> [--window W] [--bins B] [--out DIR]");
    Options o;
    o.source = argv[1];
    for (int i = 2; i < argc; i += 2) {
        const std::string name = argv[i];
        if (i + 1 >= argc) throw std::runtime_error("missing value after " + name);
        if (name == "--window") o.window = std::stoi(argv[i + 1]);
        else if (name == "--bins") o.bins = std::stoi(argv[i + 1]);
        else if (name == "--out") o.outDir = argv[i + 1];
        else throw std::runtime_error("unknown option " + name);
    }
    if (o.window < 1 || o.bins < 1) throw std::runtime_error("window and bins must be at least 1");
    return o;
}

inline data::Dataset obtainDataset(const Options& o) {
    const bool isNumber = o.source.find_first_not_of("0123456789") == std::string::npos;
    data::Dataset d = isNumber ? data::generate(std::stoull(o.source)) : data::load(o.source);
    if (d.x.size() < 1000 || d.x.size() < static_cast<std::size_t>(o.window))
        throw std::runtime_error("need at least 1000 rows, and no fewer rows than the window");
    return d;
}

// ------------------------------------------------------------------- kernels
struct Summary { double sum = 0, min = 0, max = 0; };

inline Summary summarize(const std::vector<double>& v) {
    Summary s{0.0, v[0], v[0]};
    for (double value : v) {
        s.sum += value;
        s.min = std::min(s.min, value);
        s.max = std::max(s.max, value);
    }
    return s;
}

// Sum of squared distances from the mean; divided by n this is the variance.
inline double sumSquaredDeviations(const std::vector<double>& v, double mean) {
    double total = 0;
    for (double value : v) total += (value - mean) * (value - mean);
    return total;
}

// Equal-width bins over [0, X_MAX).
inline std::vector<std::uint64_t> histogram(const std::vector<double>& v, int bins) {
    std::vector<std::uint64_t> counts(bins, 0);
    const double scale = bins / data::X_MAX;
    for (double value : v) {
        const int bin = static_cast<int>(value * scale);
        ++counts[std::min(std::max(bin, 0), bins - 1)];
    }
    return counts;
}

// out[0] = sum(dx*dx), out[1] = sum(dy*dy), out[2] = sum(dx*dy)
inline void correlationSums(const std::vector<double>& x, const std::vector<double>& y,
                            double meanX, double meanY, double out[3]) {
    out[0] = out[1] = out[2] = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double dx = x[i] - meanX, dy = y[i] - meanY;
        out[0] += dx * dx;
        out[1] += dy * dy;
        out[2] += dx * dy;
    }
}

// Average of every full window over the rows `halo` followed by `v`.
// Rolling sum: add the new row, drop the oldest one, so O(n) whatever the window.
inline std::vector<double> movingAverage(const std::vector<double>& halo,
                                         const std::vector<double>& v, int window) {
    const std::size_t h = halo.size(), n = h + v.size(), w = window;
    auto at = [&](std::size_t i) { return i < h ? halo[i] : v[i - h]; };
    std::vector<double> result(n - w + 1);
    double sum = 0;
    for (std::size_t i = 0; i < w; ++i) sum += at(i);
    result[0] = sum / w;
    for (std::size_t i = w; i < n; ++i) {
        sum += at(i) - at(i - w);
        result[i - w + 1] = sum / w;
    }
    return result;
}

// Row numbers (in the full dataset) where |z-score| > Z_THRESHOLD.
inline std::vector<std::uint64_t> findOutliers(const std::vector<double>& v, double mean,
                                               double stdDev, std::uint64_t firstRow) {
    std::vector<std::uint64_t> rows;
    for (std::size_t i = 0; i < v.size(); ++i)
        if (std::fabs((v[i] - mean) / stdDev) > data::Z_THRESHOLD) rows.push_back(firstRow + i);
    return rows;
}

// Checksum that ignores order: equal before and after sorting only if no value
// was lost, duplicated or changed.
inline std::uint64_t unorderedChecksum(const std::vector<double>& v) {
    std::uint64_t total = 0;
    for (const double& value : v) total += data::checksum(&value, 1);
    return total;
}

// -------------------------------------------------------------------- output
using Results = std::vector<std::pair<std::string, double>>;

struct TimingRow {
    std::string task;
    int         rank;
    std::string host;
    double      wallMs, computeMs, commMs; // compute + comm = wall
};

inline void printResults(const Results& results) {
    std::printf("\nRESULTS\n");
    for (const auto& r : results) std::printf("  %-24s %.10g\n", r.first.c_str(), r.second);
}

// Appends to DIR/timings.csv and DIR/results.csv. Both programs use the same columns.
inline void writeCsv(const Options& o, const std::string& program, std::uint64_t n, int ranks, int nodes,
                     const std::vector<TimingRow>& timings, const Results& results) {
    namespace fs = std::filesystem;
    fs::create_directories(o.outDir);
    const long long run = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    auto open = [&](const char* name, const char* header) {
        const fs::path path = fs::path(o.outDir) / name;
        const bool isNew = !fs::exists(path);
        std::ofstream f(path, std::ios::app);
        f.precision(17);
        if (isNew) f << header << "\n";
        return f;
    };
    std::ofstream t = open("timings.csv",
        "program,n,ranks,nodes,window,bins,run,task,rank,host,wall_ms,compute_ms,comm_ms");
    for (const TimingRow& r : timings)
        t << program << ',' << n << ',' << ranks << ',' << nodes << ',' << o.window << ',' << o.bins << ','
          << run << ',' << r.task << ',' << r.rank << ',' << r.host << ','
          << r.wallMs << ',' << r.computeMs << ',' << r.commMs << "\n";
    std::ofstream s = open("results.csv", "program,n,ranks,window,bins,run,metric,value");
    for (const auto& r : results)
        s << program << ',' << n << ',' << ranks << ',' << o.window << ',' << o.bins << ','
          << run << ',' << r.first << ',' << r.second << "\n";
    if (!t || !s) throw std::runtime_error("cannot write CSV files in " + o.outDir);
}
