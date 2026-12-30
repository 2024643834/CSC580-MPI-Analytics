# Node Master (Member 1) - Haris

Tanggungjawab: rangkaian, kluster MPI, dan melancarkan job dari master. Langkah penuh ada dalam [LANGKAH.md](../LANGKAH.md).

| Fail | Fungsi |
|---|---|
| `hostfile.txt` | Senarai IP laptop, master di baris pertama |
| `setup_node.ps1` | Sediakan satu laptop: semak MS-MPI, akaun `mpiuser`, firewall. `-Remove` untuk buang semula |
| `start_smpd.ps1` | Hidupkan `smpd` pada setiap laptop |
| `check_cluster.ps1` | Uji sambungan, pelancaran, dan pertukaran data |
| `watch_mpi.ps1` | Tunjuk kemajuan job MPI yang sedang berjalan |
| `mpi_common.ps1` | Fungsi melancarkan `mpiexec`, dikongsi dengan skrip Iman |

## Beza dengan PDF pensyarah

Ini disemak terus pada MS-MPI yang dipasang. Masukkan dalam bab *Challenges and Lessons Learned*.

| Arahan dalam PDF | Masalah | Yang betul |
|---|---|---|
| `smpd -install` | `Unknown option: -install` (pilihan ini tiada dalam MS-MPI) | Installer sudah memasang servis; atau guna `smpd -d` |
| `net start smpd` | Nama servis salah | `net start MsMpiLaunchSvc` |
| `mpiexec -n 4 -hosts 4 ...` | `only one of -n, -np or -hosts can specify the number of processes` | Buang `-n 4` |

## Untuk Q&A

- **smpd**: program pengurus pada setiap laptop. `mpiexec` di master menghubunginya melalui port 8677 dan memintanya memulakan `mpi_analytics.exe`.
- **Kenapa akaun `mpiuser` yang sama?** Laptop kita tiada domain, jadi Windows hanya menerima login dari master jika nama dan kata laluan yang sama wujud pada worker.
- **Kenapa path `C:\CSC580` sama di semua laptop?** `mpiexec` tidak menyalin program. Ia hanya memulakan fail pada path yang diberi.
- **Firewall**: port 49152-65535 digunakan untuk data antara proses. Rule kita hanya membenarkan `LocalSubnet`, iaitu laptop dalam rangkaian yang sama.
- **`MPICH_NETMASK`**: memaksa MPI guna rangkaian LAN, bukan adapter maya seperti VirtualBox atau WSL.

## Pengisytiharan AI

Kod dan dokumen dalam folder ini dihasilkan dengan bantuan Claude (AI). Seksyen 10.2 tugasan mewajibkan
penggunaan AI diisytiharkan, dan setiap ahli mesti boleh menerangkan kod semasa Q&A.
