// sequential_analytics.cpp - single-threaded baseline for all 6 tasks.
// Usage: sequential_analytics <rows | file.bin> [--window W] [--bins B] [--out DIR]
// Role: Algorithm Developer (Member 2 - Zikri)
#include "analytics_common.hpp"

static std::vector<TimingRow> timings;

// Runs one task and records its wall-clock time.
template <class Task>
static void measure(const char* name, Task task) {
    const auto start = std::chrono::high_resolution_clock::now();
    task();
    const auto end = std::chrono::high_resolution_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(end - start).count();
    timings.push_back({name, 0, "master", ms, ms, 0.0});
    std::printf("  %-20s %12.3f ms\n", name, ms);
}

static void run(const Options& o) {
    data::Dataset d = obtainDataset(o);
    std::vector<double>&x = d.x, &y = d.y;
    const std::uint64_t n = x.size();
    const std::uint64_t before = unorderedChecksum(x);
    Results results;
    std::printf("SEQUENTIAL: %llu rows\n", static_cast<unsigned long long>(n));

    // Task 1
    Summary s;
    double mean = 0, variance = 0;
    measure("Basic Statistics", [&] {
        s = summarize(x);
        mean = s.sum / n;
        variance = sumSquaredDeviations(x, mean) / n;
    });
    results = {{"mean", mean}, {"variance", variance}, {"std_dev", std::sqrt(variance)},
               {"min", s.min}, {"max", s.max}};

    // Task 2
    std::vector<std::uint64_t> counts;
    measure("Histogram", [&] { counts = histogram(x, o.bins); });

    // Task 4
    double r = 0;
    measure("Pearson Correlation", [&] {
        const double meanX = summarize(x).sum / n, meanY = summarize(y).sum / n;
        double c[3];
        correlationSums(x, y, meanX, meanY, c);
        r = c[2] / std::sqrt(c[0] * c[1]);
    });
    results.push_back({"pearson_r", r});

    // Task 6
    std::vector<std::uint64_t> outliers;
    measure("Outlier Detection", [&] {
        const double meanY = summarize(y).sum / n;
        const double sdY = std::sqrt(sumSquaredDeviations(y, meanY) / n);
        outliers = findOutliers(y, meanY, sdY, 0);
    });
    double rowSum = 0;
    for (std::uint64_t row : outliers) rowSum += static_cast<double>(row);
    results.push_back({"outlier_count", static_cast<double>(outliers.size())});
    results.push_back({"outlier_row_sum", rowSum});
    y = {}; // no longer needed: frees 0.8 GB at 100M rows

    // Task 5
    {
        std::vector<double> averages;
        measure("Moving Average", [&] { averages = movingAverage({}, x, o.window); });
        const Summary m = summarize(averages);
        results.push_back({"moving_avg_count", static_cast<double>(averages.size())});
        results.push_back({"moving_avg_min", m.min});
        results.push_back({"moving_avg_max", m.max});
        results.push_back({"moving_avg_mean", m.sum / averages.size()});
    }

    // Task 3 runs last because it reorders x in place (a copy would need 0.8 GB more).
    measure("Sorting", [&] { std::sort(x.begin(), x.end()); });
    const bool sortOk = std::is_sorted(x.begin(), x.end()) && unorderedChecksum(x) == before;
    results.push_back({"sort_ok", sortOk ? 1.0 : 0.0});
    results.push_back({"median", (x[(n - 1) / 2] + x[n / 2]) / 2});

    for (int b = 0; b < o.bins; ++b)
        results.push_back({"hist_bin_" + std::to_string(b), static_cast<double>(counts[b])});

    double total = 0;
    for (const TimingRow& t : timings) total += t.wallMs;
    std::printf("  %-20s %12.3f ms\n", "TOTAL", total);
    printResults(results);
    writeCsv(o, "sequential", n, 1, 1, timings, results);
    if (!sortOk) throw std::runtime_error("sort check failed");
}

int main(int argc, char** argv) {
    try {
        run(parseOptions(argc, argv));
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 1;
    }
}
