# Shows what the running MPI job is doing, updated every few seconds.
# Run on the MASTER in a SECOND window opened as mpiuser, before starting the job:
#   .\watch_mpi.ps1            stop with Ctrl+C (this never stops the MPI job)
# It only reads Windows counters. Progress is an ESTIMATE from the bytes that the
# network adapter sent, so other traffic on this laptop is counted too.
# Role: Node Master (Member 1 - Haris)
param([int]$Interval = 3)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\mpi_common.ps1"

$masterIp = @(Get-ClusterHosts)[0]
# .NET is used because Get-NetAdapter hides the virtual adapter of a Windows mobile hotspot.
$adapter = [Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces() |
    Where-Object { $_.GetIPProperties().UnicastAddresses.Address.IPAddressToString -contains $masterIp } | Select-Object -First 1
if (-not $adapter) { throw "This laptop does not have the first address in hostfile.txt ($masterIp). Run this on the master." }

# The running job, read from the mpiexec command line ($null if there is none).
function Get-MpiJob {
    foreach ($p in Get-CimInstance Win32_Process -Filter "Name='mpiexec.exe'") {
        if ($p.CommandLine -match '-(?:hosts|n)\s+(\d+)') {
            $ranks = [int]$Matches[1]
            if ($p.CommandLine -match 'mpi_analytics(?:\.exe)?"?\s+(\d+)') {
                $rows = [long]$Matches[1]
                $out = if ($p.CommandLine -match '--out\s+"?([^"]+?)"?\s*$') { $Matches[1] }
                return [pscustomobject]@{ Id = $p.ProcessId; Start = $p.CreationDate; Ranks = $ranks; Rows = $rows; Out = $out }
            }
        }
    }
}
function Get-SentMB { $adapter.GetIPStatistics().BytesSent / 1e6 }
function Format-Left([double]$mb, [double]$rate) {
    if ($rate -lt 0.005) { return '?' }
    $minutes = $mb / $rate / 60
    if ($minutes -lt 1) { '<1 min' } else { '~{0:N0} min' -f $minutes }
}
# Did the finished job save results, and do they equal the sequential results?
function Get-Outcome($job) {
    $file = if ($job.Out) { Get-Item (Join-Path $job.Out 'results.csv') -ErrorAction SilentlyContinue }
    if (-not $file -or $file.LastWriteTime -lt $job.Start) { return 'FAILED or stopped: no result was saved' }
    $rows = @(Import-Csv $file.FullName | Where-Object { $_.n -eq $job.Rows })
    $mpi = @($rows | Where-Object program -eq 'mpi')
    if (-not $mpi) { return 'FAILED or stopped: no result was saved' }
    $mpi = @($mpi | Where-Object run -eq $mpi[-1].run)
    if (($mpi | Where-Object metric -eq 'sort_ok').value -ne '1') { return 'WRONG RESULT: sort check failed' }
    $expected = @{}
    $rows | Where-Object program -eq 'sequential' | ForEach-Object { $expected[$_.metric] = [double]$_.value }
    if (-not $expected.Count) { return 'DONE: sort check OK (no sequential run of this size to compare with)' }
    $bad = @($mpi | Where-Object {   # same tolerance as analyze.py
        [math]::Abs([double]$_.value - $expected[$_.metric]) -gt 1e-9 * [math]::Abs($expected[$_.metric]) })
    if ($bad) { "WRONG RESULT: differs from sequential in $($bad.metric -join ', ')" } else { 'DONE: all results equal the sequential results' }
}

Write-Host "Watching adapter '$($adapter.Name)' ($masterIp). Waiting for an MPI job... (Ctrl+C to stop watching)"
$job = $null
while ($true) {
    $now = Get-MpiJob
    if ($job -and (-not $now -or $now.Id -ne $job.Id)) {
        Write-Host ("`n  {0:HH:mm:ss}  {1}, after {2:N0} s" -f (Get-Date), (Get-Outcome $job), ((Get-Date) - $job.Start).TotalSeconds)
        $job = $null
    }
    if ($now -and -not $job) {
        $job = $now
        $first = $previous = Get-SentMB
        $clock = [Diagnostics.Stopwatch]::StartNew()
        $rate = 0.0; $quiet = 0
        $late = ((Get-Date) - $job.Start).TotalSeconds -gt 10   # joined halfway: total sent is unknown
        # What the master sends: x and y to the other ranks, then its part of the sort exchange.
        # 1.05 = about 5% for packet headers and retransmissions.
        $share = ($job.Ranks - 1) / $job.Ranks
        $scatterMB = 1.05 * 16 * $job.Rows * $share / 1e6
        $sortMB = 1.05 * 8 * $job.Rows / $job.Ranks * $share / 1e6
        Write-Host ("`n{0:HH:mm:ss}  {1:N0} rows on {2} laptop(s)" -f $job.Start, $job.Rows, $job.Ranks)
    }
    elseif ($job) {
        $sent = Get-SentMB
        $speed = ($sent - $previous) / $clock.Elapsed.TotalSeconds
        $previous = $sent
        $quiet = if ($speed -lt 0.005) { $quiet + $clock.Elapsed.TotalSeconds } else { 0 }
        $clock.Restart()
        $rate = if ($rate) { 0.8 * $rate + 0.2 * $speed } else { $speed }   # smoothed
        $done = $sent - $first
        $text = if ($job.Ranks -eq 1) { 'one laptop only, no network' }
        elseif ($late) { 'started before this window: progress unknown, {0:N1} MB sent since' -f $done }
        elseif ($done -lt $scatterMB) {
            'STEP 1/2 sending data {0,3:N0}%  {1:N1}/{2:N0} MB  step ends in {3}' -f (100 * $done / $scatterMB), $done, $scatterMB, (Format-Left ($scatterMB - $done) $rate)
        } else {
            $part = [math]::Min($done - $scatterMB, $sortMB)
            'STEP 2/2 calculating and sorting {0,3:N0}%  {1:N1}/{2:N0} MB' -f (100 * $part / $sortMB), $part, $sortMB
        }
        if ($job.Ranks -gt 1) { $text += '  {0:N2} MB/s' -f $rate }
        if ($job.Ranks -gt 1 -and $quiet -ge 30) { $text += '  !! NO DATA MOVING for {0:N0} s' -f $quiet }
        Write-Host ("`r  {0:HH:mm:ss}  {1}" -f (Get-Date), $text).PadRight(118) -NoNewline
    }
    Start-Sleep -Seconds $Interval
}
