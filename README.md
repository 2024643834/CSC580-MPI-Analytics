# Distributed Data Analytics Using MPI

CSC580 Parallel Computing group project. Six analytics tasks (basic statistics, histogram, sorting,
Pearson correlation, moving average, outlier detection) written as a sequential C++17 program and as
an MS-MPI program that runs on four Windows laptops.

| Folder | Member and role | Contents |
|---|---|---|
| [Haris](Haris) | Haris, Node Master | Cluster setup, checks, hostfile, progress monitor |
| [Zikri](Zikri) | Zikri, Algorithm Developer | `sequential_analytics.cpp`, `mpi_analytics.cpp` |
| [Aiman](Aiman) | Aiman, Data Engineer | Dataset, partitioning, validation programs |
| [Iman](Iman) | Iman, Performance Analyst | Benchmark script, analysis, final results |

## Build

Install the MS-MPI runtime and SDK, then:

```bat
Aiman\build.bat
Zikri\build.bat
```

## Run

```bat
Zikri\bin\sequential_analytics 10000000
mpiexec -n 4 Zikri\bin\mpi_analytics 10000000
```

For four laptops, copy the project to `C:\CSC580` on each one, run `Haris\setup_node.ps1` and
`Haris\start_smpd.ps1`, edit `Haris\hostfile.txt`, and run `Haris\check_cluster.ps1` on the master.
All experiments: `Iman\run_benchmarks.ps1`, then `python Iman\analyze.py Iman\results\cluster`.
The full steps are in [LANGKAH.md](LANGKAH.md) (Malay).

## Results

Tables: [Iman/results/cluster/tables.md](Iman/results/cluster/tables.md). All 612 MPI values that have a
sequential counterpart match it within 1e-9. With 100 million rows on four laptops, four tasks are 1.29 to
1.41 times faster than sequential when data distribution is not counted. The complete MPI run is slower,
because sorting and distribution send most of the data over Wi-Fi.

## AI disclosure

The code and documents were produced with the help of Claude (Anthropic).
