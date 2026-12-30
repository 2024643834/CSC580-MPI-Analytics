// Proves that every row reaches the right rank unchanged, and times the transfer.
// Usage: mpiexec -n 4 test_distribution <rows | file.bin> [window] [--corrupt]
//   --corrupt deliberately changes one value on the last rank; the test must FAIL.
#include "../include/dataset.hpp"
#include "../include/partition.hpp"
#include <cstdio>

static void run(int argc, char** argv, int rank, int ranks, bool& ok) {
    if (argc < 2) throw std::runtime_error("usage: test_distribution <rows | file.bin> [window] [--corrupt]");
    const std::string source = argv[1];
    int  window  = 100;
    bool corrupt = false;
    for (int i = 2; i < argc; ++i) {
        if (std::string(argv[i]) == "--corrupt") corrupt = true;
        else window = std::stoi(argv[i]);
    }

    // Only the master has the full dataset (generated, or loaded from a file).
    data::Dataset full;
    std::uint64_t n = 0;
    if (rank == 0) {
        const bool isNumber = source.find_first_not_of("0123456789") == std::string::npos;
        full = isNumber ? data::generate(std::stoull(source)) : data::load(source);
        n = full.x.size();
    }
    MPI_Bcast(&n, 1, MPI_UINT64_T, 0, MPI_COMM_WORLD);
    const data::Partition p = data::makePartition(n, ranks);

    MPI_Barrier(MPI_COMM_WORLD);
    const double t0 = MPI_Wtime();
    std::vector<double> x = data::scatterColumn(full.x, p, MPI_COMM_WORLD);
    std::vector<double> y = data::scatterColumn(full.y, p, MPI_COMM_WORLD);
    MPI_Barrier(MPI_COMM_WORLD);
    const double t1 = MPI_Wtime();
    const std::vector<double> halo = data::exchangeHalo(x, p, window, MPI_COMM_WORLD);
    MPI_Barrier(MPI_COMM_WORLD);
    const double t2 = MPI_Wtime();

    if (corrupt && rank == ranks - 1 && !x.empty()) x.back() += 0.001;

    // Which laptop holds which rows.
    char host[MPI_MAX_PROCESSOR_NAME] = {};
    int length = 0;
    MPI_Get_processor_name(host, &length);
    std::vector<char> hosts(rank == 0 ? ranks * sizeof host : 0);
    MPI_Gather(host, sizeof host, MPI_CHAR, hosts.data(), sizeof host, MPI_CHAR, 0, MPI_COMM_WORLD);

    // Chunk checksums add up to the checksum of the original column.
    const std::uint64_t first = p.displs[rank];
    std::uint64_t local[2] = {data::checksum(x.data(), x.size(), first),
                              data::checksum(y.data(), y.size(), first)};
    std::uint64_t total[2] = {0, 0};
    MPI_Reduce(local, total, 2, MPI_UINT64_T, MPI_SUM, 0, MPI_COMM_WORLD);

    // The master tells each rank what its halo should look like.
    std::vector<std::uint64_t> expected(rank == 0 ? ranks : 0);
    for (int r = 1; rank == 0 && r < ranks; ++r) {
        const std::uint64_t haloFirst = p.displs[r] - (window - 1);
        expected[r] = data::checksum(full.x.data() + haloFirst, window - 1, haloFirst);
    }
    std::uint64_t myExpected = 0;
    MPI_Scatter(expected.data(), 1, MPI_UINT64_T, &myExpected, 1, MPI_UINT64_T, 0, MPI_COMM_WORLD);
    const int haloOk = data::checksum(halo.data(), halo.size(), first - halo.size()) == myExpected;
    int allHaloOk = 0;
    MPI_Reduce(&haloOk, &allHaloOk, 1, MPI_INT, MPI_MIN, 0, MPI_COMM_WORLD);

    if (rank != 0) return;
    std::printf("%llu rows, %d ranks, window %d\n", static_cast<unsigned long long>(n), ranks, window);
    for (int r = 0; r < ranks; ++r)
        std::printf("  rank %d on %-16s first row %10d, %10d rows\n",
                    r, &hosts[r * sizeof host], p.displs[r], p.counts[r]);
    std::fflush(stdout);

    ok &= data::report("X after scatter", total[0] == data::checksum(full.x.data(), n), "checksum vs original");
    ok &= data::report("Y after scatter", total[1] == data::checksum(full.y.data(), n), "checksum vs original");
    ok &= data::report("Halo exchange", allHaloOk == 1, std::to_string(window - 1) + " rows from left neighbour");

    const double scatterMs = (t1 - t0) * 1000, haloMs = (t2 - t1) * 1000;
    std::cout << "Scatter X+Y: " << scatterMs << " ms, halo: " << haloMs << " ms\n"
              << (ok ? "RESULT: VALID\n" : "RESULT: INVALID\n");

    const char* logName = "distribution_log.csv";
    const bool isNew = !std::filesystem::exists(logName);
    std::ofstream log(logName, std::ios::app);
    if (isNew) log << "rows,ranks,window,scatter_ms,halo_ms,valid\n";
    log << n << ',' << ranks << ',' << window << ',' << scatterMs << ',' << haloMs << ',' << (ok ? 1 : 0) << "\n";
}

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    int rank, ranks;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &ranks);
    bool ok = true;
    try {
        run(argc, argv, rank, ranks, ok);
    } catch (const std::exception& e) {
        std::fputs(("ERROR (rank " + std::to_string(rank) + "): " + e.what() + "\n").c_str(), stderr);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }
    MPI_Finalize();
    return ok ? 0 : 1;
}
