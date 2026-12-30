# Checks the cluster step by step. Run on the MASTER, in a window opened as mpiuser:
#   .\check_cluster.ps1 [-Netmask 192.168.1.0/24]
# Role: Node Master (Member 1 - Haris)
param([string]$Netmask)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\mpi_common.ps1"
$hosts = @(Get-ClusterHosts)
$project = Split-Path $PSScriptRoot

Write-Host "1. Is smpd reachable on every laptop (port 8677)?"
$failed = $false
foreach ($h in $hosts) {
    $client = New-Object Net.Sockets.TcpClient
    try { $open = $client.ConnectAsync($h, 8677).Wait(3000) } catch { $open = $false }
    $client.Close()
    if ($open) { Write-Host "   [OK]   $h" } else { Write-Host "   [FAIL] $h"; $failed = $true }
}
if ($failed) { throw 'Fix the laptops marked FAIL first: same network? correct IP? start_smpd.ps1 running?' }

Write-Host "`n2. Can the master start a program on every laptop?"
$names = @(Invoke-Mpi -Ranks $hosts.Count -Hosts $hosts -Netmask $Netmask -Exe hostname | Where-Object { $_ })
$names | ForEach-Object { Write-Host "   $_" }
$distinct = @($names | Sort-Object -Unique).Count
if ($distinct -ne $hosts.Count) { throw "Expected $($hosts.Count) different names, got $distinct." }

Write-Host "`n3. Can the laptops exchange MPI data? (Aiman's distribution test)"
Push-Location $env:TEMP   # the test writes its log in the current folder
try {
    Invoke-Mpi -Ranks $hosts.Count -Hosts $hosts -Netmask $Netmask -Exe "$project\Aiman\bin\test_distribution.exe" -ExeArgs 1000000
} finally { Pop-Location }
Write-Host "`nCLUSTER READY: $($hosts.Count) laptops"
