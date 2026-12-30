// mpi_analytics.cpp - all 6 tasks distributed over MPI ranks (one per laptop).
// Usage: mpiexec -n 4 mpi_analytics <rows | file.bin> [--window W] [--bins B] [--out DIR]
// Role: Algorithm Developer (Member 2 - Zikri)
#include "analytics_common.hpp"
#include "../Aiman/include/partition.hpp"
#include <set>

static int rankId = 0, rankCount = 1;
static const MPI_Comm WORLD = MPI_COMM_WORLD;

// ------------------------------------------------------------------- timing
static double commSeconds = 0; // time this rank spent inside MPI calls in the current task

// Every MPI call inside a task goes through comm(), so communication and
// computation can be reported separately (EXP-4).
template <class Call>
static void comm(Call call) {
    const double start = MPI_Wtime();
    call();
    commSeconds += MPI_Wtime() - start;
}

struct Timing { const char* task; double wallMs, computeMs; };
static std::vector<Timing> timings;

template <class Task>
static void measure(const char* name, Task task) {
    MPI_Barrier(WORLD); // everybody starts together
    commSeconds = 0;
    const double start = MPI_Wtime();
    task();
    const double finished = MPI_Wtime();
    MPI_Barrier(WORLD); // the task ends when the slowest rank ends
    double wall = MPI_Wtime() - start;
    MPI_Bcast(&wall, 1, MPI_DOUBLE, 0, WORLD); // rank 0's clock is the official one
    timings.push_back({name, wall * 1000, (finished - start - commSeconds) * 1000});
}

// ------------------------------------------------------------ small helpers
static double sumAll(double local) {
    double global = 0;
    comm([&] { MPI_Allreduce(&local, &global, 1, MPI_DOUBLE, MPI_SUM, WORLD); });
    return global;
}

// ------------------------------------------------------- task 3: sample sort
// 1. sort the local chunk            2. gather evenly spaced samples on rank 0
// 3. rank 0 broadcasts P-1 splitters 4. exchange: rank r receives the r-th value range
// 5. merge the P sorted runs. Rank 0 then holds the smallest values, rank P-1 the largest.
static std::vector<double> sampleSort(std::vector<double> local) {
    std::sort(local.begin(), local.end());
    if (rankCount == 1) return local;

    const int SAMPLES = 100;
    std::vector<double> samples(SAMPLES);
    for (int i = 0; i < SAMPLES; ++i) samples[i] = local[local.size() * i / SAMPLES];
    std::vector<double> allSamples(rankId == 0 ? SAMPLES * rankCount : 0);
    comm([&] { MPI_Gather(samples.data(), SAMPLES, MPI_DOUBLE, allSamples.data(), SAMPLES, MPI_DOUBLE, 0, WORLD); });

    std::vector<double> splitters(rankCount - 1);
    if (rankId == 0) {
        std::sort(allSamples.begin(), allSamples.end());
        for (int r = 1; r < rankCount; ++r) splitters[r - 1] = allSamples[r * SAMPLES];
    }
    comm([&] { MPI_Bcast(splitters.data(), rankCount - 1, MPI_DOUBLE, 0, WORLD); });

    std::vector<int> sendCounts(rankCount), sendStart(rankCount), recvCounts(rankCount), recvStart(rankCount);
    int position = 0;
    for (int r = 0; r < rankCount; ++r) {
        const auto end = r < rankCount - 1 ? std::lower_bound(local.begin(), local.end(), splitters[r]) : local.end();
        sendStart[r]  = position;
        sendCounts[r] = static_cast<int>(end - local.begin()) - position;
        position += sendCounts[r];
    }
    comm([&] { MPI_Alltoall(sendCounts.data(), 1, MPI_INT, recvCounts.data(), 1, MPI_INT, WORLD); });
    int received = 0;
    for (int r = 0; r < rankCount; ++r) {
        recvStart[r] = received;
        received += recvCounts[r];
    }
    std::vector<double> sorted(received);
    comm([&] {
        MPI_Alltoallv(local.data(), sendCounts.data(), sendStart.data(), MPI_DOUBLE,
                      sorted.data(), recvCounts.data(), recvStart.data(), MPI_DOUBLE, WORLD);
    });

    // Merge neighbouring runs in pairs until one is left.
    recvStart.push_back(received);
    for (int step = 1; step < rankCount; step *= 2)
        for (int r = 0; r + step < rankCount; r += 2 * step)
            std::inplace_merge(sorted.begin() + recvStart[r], sorted.begin() + recvStart[r + step],
                               sorted.begin() + recvStart[std::min(r + 2 * step, rankCount)]);
    return sorted;
}

// Value at a global position of the distributed sorted data (result on rank 0).
static double valueAt(const std::vector<double>& sorted, std::uint64_t firstRow, std::uint64_t position) {
    const bool mine = position >= firstRow && position < firstRow + sorted.size();
    double local = mine ? sorted[position - firstRow] : 0.0, value = 0;
    MPI_Reduce(&local, &value, 1, MPI_DOUBLE, MPI_SUM, 0, WORLD);
    return value;
}

// True on every rank if the whole distributed sequence is ascending.
static bool isGloballySorted(const std::vector<double>& sorted) {
    // Largest value held by any lower rank; -1 when there is none (all data is >= 0).
    double myMax = sorted.empty() ? -1.0 : sorted.back(), before = -1.0;
    MPI_Exscan(&myMax, &before, 1, MPI_DOUBLE, MPI_MAX, WORLD);
    if (rankId == 0) before = -1.0; // MPI leaves this undefined on rank 0
    int ok = std::is_sorted(sorted.begin(), sorted.end()) && (sorted.empty() || before <= sorted.front());
    int all = 0;
    MPI_Allreduce(&ok, &all, 1, MPI_INT, MPI_MIN, WORLD);
    return all == 1;
}

// -------------------------------------------------------------------- output
static void reportAndSave(const Options& o, std::uint64_t n, const Results& results) {
    char host[MPI_MAX_PROCESSOR_NAME] = {};
    int length = 0;
    MPI_Get_processor_name(host, &length);
    const int width = MPI_MAX_PROCESSOR_NAME, tasks = static_cast<int>(timings.size());
    std::vector<char> hosts(rankId == 0 ? rankCount * width : 0);
    MPI_Gather(host, width, MPI_CHAR, hosts.data(), width, MPI_CHAR, 0, WORLD);

    std::vector<double> mine, all(rankId == 0 ? rankCount * tasks : 0);
    for (const Timing& t : timings) mine.push_back(t.computeMs);
    MPI_Gather(mine.data(), tasks, MPI_DOUBLE, all.data(), tasks, MPI_DOUBLE, 0, WORLD);
    if (rankId != 0) return;

    std::set<std::string> nodes;
    for (int r = 0; r < rankCount; ++r) nodes.insert(&hosts[r * width]);
    std::printf("MPI: %llu rows, %d ranks on %d laptop(s)\n", static_cast<unsigned long long>(n),
                rankCount, static_cast<int>(nodes.size()));
    for (int r = 0; r < rankCount; ++r) std::printf("  rank %d: %s\n", r, &hosts[r * width]);

    std::vector<TimingRow> rows;
    double total = 0;
    std::printf("\n  %-20s %15s %21s\n", "Task", "Wall time", "Slowest computation");
    for (int t = 0; t < tasks; ++t) {
        const double wall = timings[t].wallMs;
        double slowest = 0;
        for (int r = 0; r < rankCount; ++r) {
            const double compute = all[r * tasks + t];
            slowest = std::max(slowest, compute);
            rows.push_back({timings[t].task, r, &hosts[r * width], wall, compute, std::max(0.0, wall - compute)});
        }
        total += wall;
        std::printf("  %-20s %12.3f ms %18.3f ms\n", timings[t].task, wall, slowest);
    }
    std::printf("  %-20s %12.3f ms\n", "TOTAL", total);
    std::printf("  %-20s %12.3f ms\n", "TOTAL (6 tasks only)", total - timings[0].wallMs);
    printResults(results);
    writeCsv(o, "mpi", n, rankCount, static_cast<int>(nodes.size()), rows, results);
}

// ---------------------------------------------------------------------- main
static void run(Options o) {
    data::Dataset full; // only filled on the master
    std::uint64_t n = 0;
    if (rankId == 0) {
        full = obtainDataset(o);
        n = full.x.size();
    }

    // Distribution: parameters by broadcast, data by scatter.
    data::Partition part;
    std::vector<double> x, y;
    measure("Data Distribution", [&] {
        comm([&] {
            MPI_Bcast(&n, 1, MPI_UINT64_T, 0, WORLD);
            MPI_Bcast(&o.window, 1, MPI_INT, 0, WORLD);
            MPI_Bcast(&o.bins, 1, MPI_INT, 0, WORLD);
        });
        part = data::makePartition(n, rankCount);
        comm([&] {
            x = data::scatterColumn(full.x, part, WORLD);
            y = data::scatterColumn(full.y, part, WORLD);
        });
    });
    full = {};
    const std::uint64_t firstRow = part.displs[rankId];
    const std::uint64_t myChecksum = unorderedChecksum(x);
    Results results;

    // Task 1: local sums, combined with Allreduce (mean is needed everywhere) and Reduce.
    double mean = 0, variance = 0, minimum = 0, maximum = 0;
    measure("Basic Statistics", [&] {
        const Summary s = summarize(x);
        mean = sumAll(s.sum) / n;
        const double local = sumSquaredDeviations(x, mean);
        comm([&] {
            MPI_Reduce(&local, &variance, 1, MPI_DOUBLE, MPI_SUM, 0, WORLD);
            MPI_Reduce(&s.min, &minimum, 1, MPI_DOUBLE, MPI_MIN, 0, WORLD);
            MPI_Reduce(&s.max, &maximum, 1, MPI_DOUBLE, MPI_MAX, 0, WORLD);
        });
        variance /= n;
    });
    results = {{"mean", mean}, {"variance", variance}, {"std_dev", std::sqrt(variance)},
               {"min", minimum}, {"max", maximum}};

    // Task 2: each rank counts its own rows, then the bins are added up.
    std::vector<std::uint64_t> counts(o.bins);
    measure("Histogram", [&] {
        const std::vector<std::uint64_t> local = histogram(x, o.bins);
        comm([&] { MPI_Reduce(local.data(), counts.data(), o.bins, MPI_UINT64_T, MPI_SUM, 0, WORLD); });
    });

    // Task 4: global means first, then the three sums of products.
    double r = 0;
    measure("Pearson Correlation", [&] {
        const double sums[2] = {summarize(x).sum, summarize(y).sum};
        double totals[2];
        comm([&] { MPI_Allreduce(sums, totals, 2, MPI_DOUBLE, MPI_SUM, WORLD); });
        double local[3], c[3] = {1, 1, 0};
        correlationSums(x, y, totals[0] / n, totals[1] / n, local);
        comm([&] { MPI_Reduce(local, c, 3, MPI_DOUBLE, MPI_SUM, 0, WORLD); });
        r = c[2] / std::sqrt(c[0] * c[1]);
    });
    results.push_back({"pearson_r", r});

    // Task 6: z-scores use the GLOBAL mean and deviation. Each rank finds a different
    // number of outliers, so their row numbers are collected with Gatherv.
    std::vector<std::uint64_t> outliers;
    measure("Outlier Detection", [&] {
        const double meanY = sumAll(summarize(y).sum) / n;
        const double sdY = std::sqrt(sumAll(sumSquaredDeviations(y, meanY)) / n);
        const std::vector<std::uint64_t> local = findOutliers(y, meanY, sdY, firstRow);
        const int found = static_cast<int>(local.size());
        std::vector<int> foundPerRank(rankCount), start(rankCount);
        comm([&] { MPI_Gather(&found, 1, MPI_INT, foundPerRank.data(), 1, MPI_INT, 0, WORLD); });
        if (rankId == 0) {
            for (int i = 1; i < rankCount; ++i) start[i] = start[i - 1] + foundPerRank[i - 1];
            outliers.resize(start.back() + foundPerRank.back());
        }
        comm([&] {
            MPI_Gatherv(local.data(), found, MPI_UINT64_T, outliers.data(), foundPerRank.data(), start.data(),
                        MPI_UINT64_T, 0, WORLD);
        });
    });
    double rowSum = 0;
    for (std::uint64_t row : outliers) rowSum += static_cast<double>(row);
    results.push_back({"outlier_count", static_cast<double>(outliers.size())});
    results.push_back({"outlier_row_sum", rowSum});
    y = {};

    // Task 5: the halo supplies the rows just before this chunk. Results stay distributed.
    {
        std::vector<double> averages;
        measure("Moving Average", [&] {
            std::vector<double> halo;
            comm([&] { halo = data::exchangeHalo(x, part, o.window, WORLD); });
            if (halo.size() + x.size() >= static_cast<std::size_t>(o.window))
                averages = movingAverage(halo, x, o.window);
        });
        const Summary m = averages.empty() ? Summary{0, data::X_MAX, 0} : summarize(averages);
        double local[2] = {m.sum, static_cast<double>(averages.size())}, total[2] = {0, 1}, low = 0, high = 0;
        MPI_Reduce(local, total, 2, MPI_DOUBLE, MPI_SUM, 0, WORLD);
        MPI_Reduce(&m.min, &low, 1, MPI_DOUBLE, MPI_MIN, 0, WORLD);
        MPI_Reduce(&m.max, &high, 1, MPI_DOUBLE, MPI_MAX, 0, WORLD);
        results.push_back({"moving_avg_count", total[1]});
        results.push_back({"moving_avg_min", low});
        results.push_back({"moving_avg_max", high});
        results.push_back({"moving_avg_mean", total[0] / total[1]});
    }

    // Task 3 (last, because it reorders x). The sorted data stays distributed.
    std::vector<double> sorted;
    measure("Sorting", [&] { sorted = sampleSort(std::move(x)); });

    // Untimed proof that the sort is correct: ascending, and no value lost or changed.
    const bool ascending = isGloballySorted(sorted);
    const std::uint64_t local[3] = {sorted.size(), unorderedChecksum(sorted), myChecksum};
    std::uint64_t total[3] = {};
    MPI_Allreduce(local, total, 3, MPI_UINT64_T, MPI_SUM, WORLD);
    const bool sortOk = ascending && total[0] == n && total[1] == total[2];
    std::uint64_t mySize = sorted.size(), sortedStart = 0;
    MPI_Exscan(&mySize, &sortedStart, 1, MPI_UINT64_T, MPI_SUM, WORLD);
    if (rankId == 0) sortedStart = 0;
    const double lowMid  = valueAt(sorted, sortedStart, (n - 1) / 2);
    const double highMid = valueAt(sorted, sortedStart, n / 2);
    results.push_back({"sort_ok", sortOk ? 1.0 : 0.0});
    results.push_back({"median", (lowMid + highMid) / 2});

    for (int b = 0; b < o.bins; ++b)
        results.push_back({"hist_bin_" + std::to_string(b), static_cast<double>(counts[b])});
    reportAndSave(o, n, results);
    if (!sortOk) throw std::runtime_error("sort check failed");
}

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(WORLD, &rankId);
    MPI_Comm_size(WORLD, &rankCount);
    try {
        run(parseOptions(argc, argv));
    } catch (const std::exception& e) {
        std::fputs(("ERROR (rank " + std::to_string(rankId) + "): " + e.what() + "\n").c_str(), stderr);
        MPI_Abort(WORLD, 1);
    }
    MPI_Finalize();
    return 0;
}
