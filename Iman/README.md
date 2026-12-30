# Performance Analyst (Member 4) - Iman

| Fail | Fungsi |
|---|---|
| `run_benchmarks.ps1` | Jalankan semua eksperimen (3 ulangan) dan simpan CSV. Run MPI yang terputus dicuba semula sampai 3 kali |
| `analyze.py` | Hasilkan `tables.md`, 5 carta wajib dan 1 carta tambahan |

```powershell
.\run_benchmarks.ps1 -Local             # latihan pada satu laptop
.\run_benchmarks.ps1                    # kluster sebenar
.\run_benchmarks.ps1 -Demo              # demo langsung: 10M, sekali sahaja
python analyze.py results\cluster
```

Keputusan lama tidak dipadam; foldernya dinamakan semula kepada `..._old_<tarikh>`.
Carta daripada larian satu laptop bertanda **LOCAL TEST** dan tidak boleh dimasukkan sebagai keputusan kluster.

## Eksperimen

| Eksperimen | Di mana dalam hasil |
|---|---|
| EXP-1 Baseline, EXP-3 Per tugas | Jadual pertama, carta 1, 3, 4 |
| EXP-2 Saiz data | Jadual EXP-2 dan weak scaling, carta 2 |
| EXP-4 Komunikasi | Jadual EXP-4, panel bawah carta 3 |
| EXP-5 Bilangan node | Jadual EXP-5, carta 5 |

## Untuk Q&A

- **Speedup** = Tseq / Tpar. **Efficiency** = speedup / P x 100%. **Overhead** = P x Tpar - Tseq.
- **Dua jenis speedup dilaporkan:** "6 tasks only" (data sudah berada pada laptop) dan "Including distribution" (termasuk masa scatter). Laporkan kedua-duanya.
- **MPI + waiting** ialah masa task tolak masa pengiraan, jadi ia termasuk masa menunggu laptop yang lebih perlahan.
- **Amdahl:** pecahan bersiri f dikira daripada speedup dengan 2 laptop (kaedah Karp-Flatt), kemudian formula Smax meramal 3 dan 4 laptop. Amdahl tidak mengambil kira kos rangkaian, jadi keputusan sebenar boleh lari daripada ramalan.
- **Kenapa median 3 larian?** Supaya satu larian yang terganggu tidak mengubah keputusan.
- **EXP-5** menunjukkan prestasi dengan lebih sedikit node. MPI biasa tidak pulih sendiri: jika satu laptop mati semasa job, seluruh job gagal dan perlu dilancarkan semula dengan baki laptop.

## Pengisytiharan AI

Kod dan dokumen dalam folder ini dihasilkan dengan bantuan Claude (AI). Seksyen 10.2 tugasan mewajibkan
penggunaan AI diisytiharkan, dan setiap ahli mesti boleh menerangkan kod semasa Q&A.
