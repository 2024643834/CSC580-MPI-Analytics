// partition.hpp - how rows are divided between MPI ranks and sent to them.
// Role: Data Engineer (Member 3 - Aiman)
#pragma once
#include <mpi.h>
#include <climits>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace data {

// Block partition: rank r owns rows [displs[r], displs[r] + counts[r]).
struct Partition {
    std::vector<int> counts;
    std::vector<int> displs;
};

// Each rank gets n / ranks rows; the first (n % ranks) ranks get one extra.
// Chunk sizes therefore never differ by more than one row.
inline Partition makePartition(std::uint64_t n, int ranks) {
    if (n > INT_MAX) throw std::runtime_error("MPI_Scatterv uses int: at most 2147483647 rows");
    Partition p;
    p.counts.resize(ranks);
    p.displs.resize(ranks);
    const int base = static_cast<int>(n / ranks), extra = static_cast<int>(n % ranks);
    int next = 0;
    for (int r = 0; r < ranks; ++r) {
        p.counts[r] = base + (r < extra ? 1 : 0);
        p.displs[r] = next;
        next += p.counts[r];
    }
    return p;
}

// Collective. `full` is only read on rank 0; every rank gets its own chunk back.
inline std::vector<double> scatterColumn(const std::vector<double>& full, const Partition& p, MPI_Comm comm) {
    int rank;
    MPI_Comm_rank(comm, &rank);
    std::vector<double> local(p.counts[rank]);
    MPI_Scatterv(full.data(), p.counts.data(), p.displs.data(), MPI_DOUBLE,
                 local.data(), p.counts[rank], MPI_DOUBLE, 0, comm);
    return local;
}

// Collective. For a moving average, the first window of a chunk needs the last
// (window - 1) rows of the previous rank. Returns those rows (empty on rank 0).
inline std::vector<double> exchangeHalo(const std::vector<double>& local, const Partition& p,
                                        int window, MPI_Comm comm) {
    int rank, ranks;
    MPI_Comm_rank(comm, &rank);
    MPI_Comm_size(comm, &ranks);
    const int halo = window - 1;
    if (halo < 0) throw std::runtime_error("window must be at least 1");
    // counts.back() is the smallest chunk; every rank evaluates the same condition.
    if (ranks > 1 && p.counts.back() < halo)
        throw std::runtime_error("window is larger than a chunk: use more rows or fewer ranks");

    const int left  = rank > 0 ? rank - 1 : MPI_PROC_NULL;
    const int right = rank < ranks - 1 ? rank + 1 : MPI_PROC_NULL;
    std::vector<double> received(rank > 0 ? halo : 0);
    const double* tail = right == MPI_PROC_NULL ? nullptr : local.data() + local.size() - halo;
    MPI_Sendrecv(tail, right == MPI_PROC_NULL ? 0 : halo, MPI_DOUBLE, right, 0,
                 received.data(), static_cast<int>(received.size()), MPI_DOUBLE, left, 0,
                 comm, MPI_STATUS_IGNORE);
    return received;
}

} // namespace data
