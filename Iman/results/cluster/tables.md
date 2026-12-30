# Benchmark results

4 MPI processes on 4 laptop(s). Times are medians of the repeated runs.

## Correctness

612 of 612 MPI results match the sequential results (tolerance 1e-9).

## EXP-1 and EXP-3: sequential vs MPI per task, 10,000,000 rows

| Task | T_seq (ms) | T_par (ms) | Speedup | Efficiency (%) | Overhead P*Tpar-Tseq (ms) |
|---|---|---|---|---|---|
| Basic Statistics | 15.00 | 36.90 | 0.41 | 10.16 | 132.60 |
| Histogram | 11.52 | 33.63 | 0.34 | 8.57 | 123.01 |
| Sorting | 283.91 | 6,913.80 | 0.04 | 1.03 | 27,371.30 |
| Pearson Correlation | 23.29 | 67.62 | 0.34 | 8.61 | 247.18 |
| Moving Average | 19.03 | 43.16 | 0.44 | 11.02 | 153.63 |
| Outlier Detection | 25.55 | 53.06 | 0.48 | 12.04 | 186.71 |
| 6 tasks only | 378.30 | 7,148.18 | 0.05 | 1.32 | 28,214.43 |
| Including distribution | 378.30 | 14,936.84 | 0.03 | 0.63 | 59,369.06 |

## EXP-3 at the largest size: 100,000,000 rows

| Task | T_seq (ms) | T_par (ms) | Speedup | Efficiency (%) | Overhead P*Tpar-Tseq (ms) |
|---|---|---|---|---|---|
| Basic Statistics | 152.18 | 107.85 | 1.41 | 35.28 | 279.23 |
| Histogram | 114.88 | 89.01 | 1.29 | 32.26 | 241.17 |
| Sorting | 3,175.94 | 75,253.74 | 0.04 | 1.06 | 297,839.02 |
| Pearson Correlation | 231.39 | 174.82 | 1.32 | 33.09 | 467.89 |
| Moving Average | 215.65 | 166.89 | 1.29 | 32.30 | 451.91 |
| Outlier Detection | 270.29 | 272.54 | 0.99 | 24.79 | 819.88 |

## EXP-2: dataset size

| Rows | Scope | T_seq (ms) | T_par (ms) | Speedup | Efficiency (%) | Overhead P*Tpar-Tseq (ms) |
|---|---|---|---|---|---|---|
| 1,000,000 | 6 tasks only | 34.21 | 952.94 | 0.04 | 0.90 | 3,777.55 |
| 1,000,000 | Including distribution | 34.21 | 2,084.73 | 0.02 | 0.41 | 8,304.71 |
| 10,000,000 | 6 tasks only | 378.30 | 7,148.18 | 0.05 | 1.32 | 28,214.43 |
| 10,000,000 | Including distribution | 378.30 | 14,936.84 | 0.03 | 0.63 | 59,369.06 |
| 100,000,000 | 6 tasks only | 4,160.33 | 76,064.86 | 0.05 | 1.37 | 300,099.11 |
| 100,000,000 | Including distribution | 4,160.33 | 156,687.49 | 0.03 | 0.66 | 622,589.64 |

### Weak scaling (same number of rows per process)

| Processes | Rows | 6 tasks (ms) | Weak efficiency (%) |
|---|---|---|---|
| 1 | 2,500,000 | 128.31 | 100.00 |
| 2 | 5,000,000 | 1,459.23 | 8.79 |
| 3 | 7,500,000 | 5,062.04 | 2.53 |
| 4 | 10,000,000 | 7,148.18 | 1.80 |

## EXP-4: communication overhead, 10,000,000 rows (mean over processes)

| Task | Computation (ms) | MPI + waiting (ms) | MPI share (%) |
|---|---|---|---|
| Data Distribution | 0.02 | 7,788.64 | 100.00 |
| Basic Statistics | 11.37 | 24.38 | 68.19 |
| Histogram | 10.19 | 24.71 | 70.80 |
| Sorting | 181.50 | 6,726.43 | 97.37 |
| Pearson Correlation | 17.80 | 48.59 | 73.19 |
| Moving Average | 15.30 | 25.75 | 62.73 |
| Outlier Detection | 19.38 | 31.56 | 61.95 |

## EXP-5: number of nodes, 10,000,000 rows

| Processes | 6 tasks (ms) | Distribution (ms) | Speedup, 6 tasks | Speedup, incl. distribution |
|---|---|---|---|---|
| 1 | 531.31 | 36.48 | 0.71 | 0.67 |
| 2 | 3,106.12 | 10,483.88 | 0.12 | 0.03 |
| 3 | 6,055.76 | 8,673.36 | 0.06 | 0.03 |
| 4 | 7,148.18 | 7,788.66 | 0.05 | 0.03 |
