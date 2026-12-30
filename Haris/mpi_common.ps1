# Shared functions. Used by check_cluster.ps1 and Iman's run_benchmarks.ps1.
# Role: Node Master (Member 1 - Haris)

# Returns the addresses in hostfile.txt, in order.
function Get-ClusterHosts([string]$HostFile = "$PSScriptRoot\hostfile.txt") {
    foreach ($line in Get-Content $HostFile) {
        $text = ($line -split '#')[0].Trim()
        if ($text) { ($text -split '\s+')[0] }
    }
}

# Runs an MPI program with one process per laptop on the first $Ranks hosts,
# or with all processes on this laptop when $Hosts is empty (local test).
function Invoke-Mpi([int]$Ranks, [string[]]$Hosts, [string]$Netmask, [string]$Exe, [string[]]$ExeArgs) {
    if ($Hosts) {
        if ($Hosts.Count -lt $Ranks) { throw "hostfile.txt has only $($Hosts.Count) hosts, need $Ranks" }
        $options = @('-hosts', $Ranks)
        foreach ($h in $Hosts[0..($Ranks - 1)]) { $options += $h, 1 }
        # Restrict MPI to the LAN, otherwise it may pick a VirtualBox/WSL adapter and hang.
        if ($Netmask) { $options += '-env', 'MPICH_NETMASK', $Netmask }
    } else {
        $options = @('-n', $Ranks)
    }
    & mpiexec @options $Exe @ExeArgs
    if ($LASTEXITCODE -ne 0) { throw "mpiexec failed (exit code $LASTEXITCODE)" }
}
