# Data Engineer (Member 3) - Aiman

Tanggungjawab: penyediaan dataset, strategi pembahagian data, dan pengesahan data.

| Fail | Fungsi |
|---|---|
| `include/dataset.hpp` | Jana, simpan, baca dan sahkan dataset (tanpa MPI) |
| `include/partition.hpp` | Bahagi data antara rank, `MPI_Scatterv`, pertukaran halo |
| `src/generate_dataset.cpp` | Program menjana fail dataset |
| `src/validate_dataset.cpp` | Program mengesahkan fail dataset |
| `src/test_distribution.cpp` | Program MPI yang membuktikan setiap baris sampai ke rank yang betul |
| `build.bat` | Compile semua ke `bin\` (guna `cl` jika ada, jika tidak `g++`) |

## Cara guna

```bat
build.bat
bin\generate_dataset 1000000   data_small.bin
bin\generate_dataset 10000000  data_medium.bin
bin\generate_dataset 100000000 data_large.bin
bin\validate_dataset data_medium.bin

rem Ujian pada satu laptop
mpiexec -n 4 bin\test_distribution 10000000

rem Ujian pada 4 laptop: exe mesti berada pada path yang sama di semua laptop
mpiexec -hosts 4 <IP1> 1 <IP2> 1 <IP3> 1 <IP4> 1 C:\CSC580\Aiman\bin\test_distribution.exe 10000000

rem Demo: rosakkan satu nilai dengan sengaja, keputusan mesti INVALID
mpiexec -n 4 bin\test_distribution 10000000 100 --corrupt
```

`test_distribution` menerima bilangan baris atau nama fail `.bin`. Fail hanya perlu ada pada master.
Masa scatter dan halo ditambah ke `distribution_log.csv` dalam folder semasa (berguna untuk EXP-4).

## Dataset

| Lajur | Kandungan | Digunakan untuk |
|---|---|---|
| X | Seragam dalam [0, 10000), seed 42 | Statistik, histogram, sorting, moving average |
| Y | `0.8 * X + noise` [-1000, 1000), dengan 1 outlier bagi setiap 1000 baris | Korelasi Pearson (dengan X), pengesanan outlier |

- **Kenapa outlier dalam Y?** Data seragam mempunyai |z| maksimum kira-kira 1.73, jadi X tidak akan ada
  outlier langsung pada had |z| > 3. Outlier dalam Y dimasukkan pada kadar tetap, jadi jawapan
  betul diketahui: tepat `N / 1000`.
- **Kenapa tidak guna `std::uniform_real_distribution`?** Hasilnya boleh berbeza antara compiler.
  Penukaran dalam `uniform()` memberi nombor yang sama pada semua compiler.
- **Saiz:** 16 bait setiap baris, iaitu 16 MB (1M), 160 MB (10M) dan 1.6 GB (100M).

Jawapan rujukan untuk menyemak program sequential dan MPI:

| N | Mean X | Std dev X (populasi) | Pearson r | Outlier Y |
|---|---|---|---|---|
| 1,000,000 | 5004.564637 | 2885.736278 | 0.925453 | 1,000 |
| 10,000,000 | 5000.952552 | 2886.754059 | 0.925275 | 10,000 |

## Strategi pembahagian

Pembahagian blok: setiap rank mendapat `N / P` baris berturutan, dan `N % P` rank pertama mendapat satu
baris tambahan. Beza saiz antara rank paling banyak satu baris, jadi beban seimbang (dengan andaian
laptop sama laju). Contoh 10 baris, 4 rank: `counts = 3 3 2 2`, `displs = 0 3 6 8`.

**Halo untuk moving average:** tetingkap pertama setiap rank memerlukan `window - 1` baris terakhir
daripada rank sebelumnya. `exchangeHalo` menghantarnya dengan `MPI_Sendrecv`. Tanpa halo, hasil di
sempadan setiap chunk akan hilang atau salah.

## Pengesahan

1. **Fail:** format, saiz, dan checksum X dan Y.
2. **Kandungan:** tiada NaN/Inf, X dalam julat, mean dan sisihan piawai hampir dengan teori, korelasi, bilangan outlier.
3. **Selepas scatter:** setiap rank mengira checksum chunk sendiri, dan `MPI_Reduce(MPI_SUM)` menjumlahkannya.
   Jumlahnya mesti sama dengan checksum lajur asal. Nombor baris dimasukkan dalam pengiraan, jadi
   nilai yang betul di tempat yang salah pun dikesan.

## Untuk Zikri: cara guna dalam `mpi_analytics.cpp`

```cpp
#include "../Aiman/include/dataset.hpp"
#include "../Aiman/include/partition.hpp"

data::Dataset full;
if (rank == 0) full = data::generate(n);          // atau data::load("data_medium.bin")
MPI_Bcast(&n, 1, MPI_UINT64_T, 0, MPI_COMM_WORLD); // n ialah std::uint64_t

data::Partition p = data::makePartition(n, ranks);
std::vector<double> x = data::scatterColumn(full.x, p, MPI_COMM_WORLD);
std::vector<double> y = data::scatterColumn(full.y, p, MPI_COMM_WORLD);
std::vector<double> halo = data::exchangeHalo(x, p, window, MPI_COMM_WORLD); // kosong pada rank 0
```

Program sequential guna `data::generate(n)` yang sama, supaya kedua-dua program memproses data yang serupa.
`p.counts` dan `p.displs` boleh diguna semula untuk `MPI_Gatherv`.

## Had

- **RAM untuk 100M:** master memegang data penuh (1.6 GB) serta chunk sendiri (0.4 GB). Pilih laptop
  dengan RAM kosong paling banyak sebagai master.
- **Rangkaian:** untuk 100M pada 4 laptop, scatter menghantar 1.2 GB. Pada Wi-Fi ini boleh mengambil masa
  lebih lama daripada pengiraan, jadi guna Ethernet jika boleh dan laporkan masa scatter secara berasingan.
- `MPI_Scatterv` menggunakan `int`, jadi N maksimum ialah 2,147,483,647.
- `window - 1` tidak boleh melebihi saiz chunk terkecil; program berhenti dengan mesej ralat.

## Pengisytiharan AI

Kod dan dokumen dalam folder ini dihasilkan dengan bantuan Claude (AI). Seksyen 10.2 tugasan mewajibkan
penggunaan AI diisytiharkan, dan setiap ahli mesti boleh menerangkan kod semasa Q&A.
