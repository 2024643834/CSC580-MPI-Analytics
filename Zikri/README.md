# Algorithm Developer (Member 2) - Zikri

| Fail | Fungsi |
|---|---|
| `analytics_common.hpp` | Pengiraan yang dikongsi kedua-dua program, dan output CSV |
| `sequential_analytics.cpp` | Versi satu thread (baseline), masa diukur dengan `<chrono>` |
| `mpi_analytics.cpp` | Versi MPI, masa diukur dengan `MPI_Wtime` |
| `build.bat` | Compile ke `bin\` |

```bat
build.bat
bin\sequential_analytics 10000000
mpiexec -n 4 bin\mpi_analytics 10000000
```

Pilihan: `--window 100`, `--bins 20`, `--out results`. Dataset datang daripada kod Aiman; nama fail `.bin` juga diterima.

## Algoritma MPI

| Tugas | Cara | Fungsi MPI |
|---|---|---|
| Agihan data | Hantar N dan parameter, kemudian N/P baris kepada setiap rank | `Bcast`, `Scatterv` |
| 1. Statistik | Jumlah tempatan, mean global, kemudian varians | `Allreduce`, `Reduce` |
| 2. Histogram | Setiap rank kira bin sendiri, kemudian dijumlahkan | `Reduce` |
| 3. Sorting | Sample sort (lihat bawah) | `Gather`, `Bcast`, `Alltoall`, `Alltoallv` |
| 4. Pearson | Mean global X dan Y, kemudian tiga hasil tambah | `Allreduce`, `Reduce` |
| 5. Moving average | Ambil `window - 1` baris daripada jiran kiri, kemudian rolling sum | `Sendrecv` |
| 6. Outlier (pada Y) | Z-score dengan mean dan sisihan piawai **global**, kumpul nombor baris | `Allreduce`, `Gather`, `Gatherv` |

**Sample sort:** (1) setiap rank sort chunk sendiri; (2) hantar 100 sampel ke rank 0; (3) rank 0 pilih P-1
nilai pemisah dan broadcast; (4) tukar data supaya rank r mendapat julat nilai ke-r; (5) gabungkan P bahagian
yang sudah tersusun.

## Untuk Q&A

- **Kenapa sorting dijalankan terakhir?** Ia menyusun semula X di tempat asal, sedangkan moving average perlukan susunan asal. Ini juga jimat 0.8 GB RAM pada 100M.
- **Data tersusun tidak dikumpul ke master.** Rank 0 memegang nilai terkecil dan rank 3 yang terbesar. Hasil moving average juga kekal teragih. Sebut perkara ini dalam laporan, kerana mengumpulnya akan menambah masa rangkaian.
- **Bagaimana kita tahu sorting betul?** Program menyemak susunan dalam dan antara rank, bilangan baris, dan checksum sebelum dan selepas (`sort_ok = 1`). Semakan ini tidak termasuk dalam masa.
- **Kenapa hasil MPI boleh berbeza pada digit ke-13?** Nombor perpuluhan dijumlahkan dalam susunan berbeza.
- **Masa yang diukur** bermula dan berakhir dengan `MPI_Barrier`, jadi ia ikut rank paling lambat. Menjana data tidak termasuk dalam masa.

## Pengisytiharan AI

Kod dan dokumen dalam folder ini dihasilkan dengan bantuan Claude (AI). Seksyen 10.2 tugasan mewajibkan
penggunaan AI diisytiharkan, dan setiap ahli mesti boleh menerangkan kod semasa Q&A.
