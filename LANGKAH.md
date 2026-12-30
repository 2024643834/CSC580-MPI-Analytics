# Langkah penuh: CSC580 Group Assignment

Ikut turutan. **SEMUA** = buat pada keempat-empat laptop. **MASTER** = laptop Haris sahaja.

## Bahagian 1: Cuba pada satu laptop dahulu (setiap ahli)

1. Pasang `msmpisetup.exe`, `msmpisdk.msi`, compiler C++ (Visual Studio Build Tools atau `g++`) dan Python.
2. Buka PowerShell dalam folder projek:

   ```powershell
   Set-ExecutionPolicy -Scope Process Bypass
   .\Aiman\build.bat
   .\Zikri\build.bat
   pip install -r Iman\requirements.txt
   .\Iman\run_benchmarks.ps1 -Local
   python Iman\analyze.py Iman\results\local
   ```

3. Baca README dalam folder masing-masing, terutamanya bahagian "Untuk Q&A".

## Bahagian 2: Sediakan kluster

1. **SEMUA:** sambung ke rangkaian yang sama. Kabel Ethernet dan switch jauh lebih baik daripada Wi-Fi.
   Wi-Fi kampus selalunya menghalang laptop berhubung antara satu sama lain; guna router sendiri.
2. **SEMUA:** pasang `msmpisetup.exe` (versi yang sama).
3. **MASTER:** compile projek (Bahagian 1), kemudian salin **seluruh folder projek** ke setiap laptop sebagai `C:\CSC580`,
   termasuk laptop master sendiri. Guna *copy*, bukan *move*. Semua laptop mesti ada `.exe` yang sama.
4. **SEMUA:** buka PowerShell **sebagai Administrator**:

   ```powershell
   Set-ExecutionPolicy -Scope Process Bypass
   C:\CSC580\Haris\setup_node.ps1
   ```

   Skrip ini membuat akaun `mpiuser` (guna kata laluan yang **sama** pada semua laptop), membuka firewall untuk
   rangkaian tempatan sahaja, dan memaparkan IP laptop. **Ambil screenshot** (rubrik A1, A2).
5. **MASTER:** masukkan IP semua laptop dalam `C:\CSC580\Haris\hostfile.txt`, master di baris pertama.
   IP boleh berubah setiap kali sambung semula, jadi semak dengan `ipconfig` sebelum demo.
6. **SEMUA:** dalam PowerShell biasa, hidupkan smpd dan **biarkan tetingkap baharu itu terbuka**:

   ```powershell
   Set-ExecutionPolicy -Scope Process Bypass
   C:\CSC580\Haris\start_smpd.ps1
   ```

7. **MASTER:** buka tetingkap sebagai `mpiuser`, kemudian uji kluster di dalamnya:

   ```powershell
   runas /user:mpiuser "powershell -NoExit -ExecutionPolicy Bypass"
   # dalam tetingkap baharu:
   cd C:\CSC580
   .\Haris\check_cluster.ps1
   ```

   Mesti nampak 4 nama laptop berbeza dan `CLUSTER READY`. **Ambil screenshot** (rubrik A2, A3).

Arahan manual untuk ditunjukkan kepada pensyarah:

```powershell
mpiexec -hosts 4 <IP1> 1 <IP2> 1 <IP3> 1 <IP4> 1 hostname
mpiexec -n 4 -machinefile Haris\hostfile.txt hostname
```

### Kalau ada masalah

| Gejala | Cuba |
|---|---|
| `[FAIL]` pada langkah 1 | IP salah, rangkaian lain, smpd belum hidup, atau antivirus pihak ketiga menyekat |
| `Access is denied` | Kata laluan `mpiuser` tidak sama, atau arahan tidak dijalankan dalam tetingkap `mpiuser`. Cuba juga `$env:MPIEXEC_DISABLE_KERB = 2` sebelum `mpiexec` |
| `hostname` berjaya tetapi ujian data tergantung | Tambah `-Netmask 192.168.1.0/24` (ikut IP anda) pada `check_cluster.ps1` dan `run_benchmarks.ps1`. Semak juga Block rule dalam firewall |
| `smpd -d` tetap gagal | Guna servis. SEMUA (Administrator): tutup tetingkap smpd, kemudian `Start-Service MsMpiLaunchSvc`. MASTER (tetingkap `mpiuser`): `mpiexec -pwd <kata laluan> -saveCreds -hosts 4 <IP1> 1 ... hostname` sekali, kemudian ulang langkah 7 |

## Bahagian 3: Jalankan eksperimen

1. **SEMUA:** pasang pengecas, tutup program lain, dan pastikan laptop tidak *sleep*.
2. **MASTER** (tetingkap `mpiuser`):

   ```powershell
   cd C:\CSC580\Iman
   .\run_benchmarks.ps1
   ```

   Saiz 100M perlukan kira-kira 2 GB RAM kosong pada master. Jika ada amaran `SKIPPED`, tutup program lain dan ulang.
3. **MASTER** (tetingkap **biasa**, kerana Python mungkin tiada pada akaun `mpiuser`):

   ```powershell
   cd C:\CSC580\Iman
   python analyze.py results\cluster
   ```

4. Semak `results\cluster\tables.md`: mesti tertulis **4 laptop(s)**, semua hasil MPI sepadan, dan ada tiga saiz data.

**Jangan terkejut jika speedup rendah.** Program sequential mengambil kira-kira 0.5 saat sahaja untuk 10M baris, manakala
scatter menghantar 120 MB melalui rangkaian (anggaran 1 saat dengan Ethernet gigabit, beberapa saat dengan Wi-Fi). Jadi
"Including distribution" mungkin di bawah 1x. Ini keputusan yang sah. Terangkan dengan EXP-4 dan overhead, dan jangan
ubah nombor. Speedup "6 tasks only" menunjukkan manfaat pengiraan selari itu sendiri.

## Bahagian 4: Hantar

| Perkara | Siapa | Nota |
|---|---|---|
| D1 GitHub | Haris | Commit semua folder termasuk `Iman\results\cluster`. Jangan masukkan kata laluan `mpiuser` |
| D2 Laporan PDF, min. 15 muka surat | Semua | 12 seksyen ikut soalan. Bahan ada dalam README, `tables.md` dan carta |
| D3 Demo | Semua | Lihat bawah |
| D4 Slaid, 15-20 minit | Semua | Setiap ahli bentang bahagian sendiri |
| D5 Penilaian rakan | Individu | Isi sendiri secara sulit |

Pembahagian laporan yang dicadangkan: **Haris** System Setup, Challenges; **Zikri** Algorithm Design, Implementation;
**Aiman** Introduction, Experimental Setup (dataset); **Iman** Results and Discussion, Conclusion.
Isytiharkan penggunaan AI dalam laporan (seksyen 10.2).

## Bahagian 5: Hari demo

1. Datang awal. Semak IP, kemas kini `hostfile.txt`, jalankan `start_smpd.ps1` pada semua laptop.
2. **Haris:** `.\Haris\check_cluster.ps1`
3. **Aiman:** tunjuk data rosak dikesan (keputusan mesti `INVALID`):
   `mpiexec -n 4 Aiman\bin\test_distribution.exe 1000000 100 --corrupt`
4. **Zikri dan Iman:** `.\Iman\run_benchmarks.ps1 -Demo`, kemudian `python Iman\analyze.py Iman\results\demo` (tetingkap biasa).

## Selepas tugasan selesai

**SEMUA** (Administrator): `C:\CSC580\Haris\setup_node.ps1 -Remove` untuk membuang akaun `mpiuser` dan firewall rules.
