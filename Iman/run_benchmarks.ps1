# Runs every experiment and appends the measurements to CSV files.
#   .\run_benchmarks.ps1                       cluster, using ..\Haris\hostfile.txt
#   .\run_benchmarks.ps1 -Local                practice run on one laptop
#   .\run_benchmarks.ps1 -Demo                 live demo: medium size only, one run
# Then: python analyze.py results\cluster      (or results\local, results\demo)
# Role: Performance Analyst (Member 4 - Iman)
param(
    [switch]$Local,
    [switch]$Demo,
    [long[]]$Sizes = @(1000000, 10000000, 100000000),
    [int]$Repeats = 3,
    [int]$LargeRepeats = $Repeats,   # rounds that include sizes above 10M (the last rounds)
    [int]$Attempts = 3,   # tries per MPI run, because Wi-Fi can drop a connection
    [string]$Netmask,     # e.g. 192.168.1.0/24, only needed if MPI hangs
    [switch]$Force        # run a size even if free memory looks too low
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\Haris\mpi_common.ps1"
$bin    = (Resolve-Path "$PSScriptRoot\..\Zikri\bin").Path
$hosts  = if ($Local) { @() } else { @(Get-ClusterHosts) }
$max    = if ($Local) { 4 } else { $hosts.Count }
$medium = 10000000
if ($Demo) { $Sizes = @($medium); $Repeats = 1 }

$name = if ($Demo) { 'demo' } elseif ($Local) { 'local' } else { 'cluster' }
$out  = "$PSScriptRoot\results\$name"
if (Test-Path $out) {   # never mix old and new measurements
    Rename-Item $out "${name}_old_$(Get-Date -Format yyyyMMdd_HHmmss)"
}
New-Item -ItemType Directory $out | Out-Null

function Test-Memory([long]$n) {
    # 16 bytes per row; the cluster master also keeps its own chunk; locally all chunks are here.
    $factor = if ($Local) { 2.1 } else { 1.3 }
    $need = 16 * $n * $factor / 1GB
    $free = (Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory * 1KB / 1GB
    if ($need -le $free -or $Force) { return $true }
    Write-Warning ("SKIPPED {0:N0} rows: needs {1:N1} GB, only {2:N1} GB free. Close other programs, or use -Force." -f $n, $need, $free)
    return $false
}
function Show([string]$text) { Write-Host "`n===== $text =====" -ForegroundColor Cyan }
function Run-Sequential([long]$n) {
    Show "Sequential, $n rows"
    & "$bin\sequential_analytics.exe" $n --out $out | Where-Object { $_ -notmatch 'hist_bin' }
    if ($LASTEXITCODE -ne 0) { throw 'sequential_analytics failed' }
}
function Get-CsvSize {
    (Get-ChildItem "$out\timings.csv", "$out\results.csv" -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum
}
$givenUp = @()
function Run-Mpi([long]$n, [int]$ranks) {
    for ($try = 1; $try -le $Attempts; $try++) {
        Show "MPI, $n rows, $ranks processes (attempt $try of $Attempts)"
        $before = Get-CsvSize
        try {
            Invoke-Mpi -Ranks $ranks -Hosts $hosts -Netmask $Netmask -Exe "$bin\mpi_analytics.exe" -ExeArgs $n, '--out', $out |
                Where-Object { $_ -notmatch 'hist_bin' }
            return
        } catch {
            # A dropped connection stops the program before it saves anything. If it did
            # save rows, the failure is something else (e.g. a wrong sort): do not hide it.
            if ((Get-CsvSize) -ne $before) { throw }
            Write-Warning "$_"
            # Keep a record, so failed attempts can be reported.
            "$(Get-Date -Format s),$n,$ranks,$try" | Add-Content "$out\failures.csv"
            if ($try -lt $Attempts) { Start-Sleep -Seconds 10 }
        }
    }
    $script:givenUp += "$n rows, $ranks processes"
    Write-Warning "GAVE UP on this run after $Attempts attempts. Continuing with the next one."
}

$Sizes = @($Sizes | Where-Object { Test-Memory $_ })
for ($i = 1; $i -le $Repeats; $i++) {
    Write-Host "`n########## Round $i of $Repeats ##########"
    foreach ($n in $Sizes) {            # EXP-1, 2, 3, 4
        if ($n -gt $medium -and $i -le $Repeats - $LargeRepeats) { continue }
        Run-Sequential $n
        Run-Mpi $n $max
    }
    if (-not $Demo) {
        for ($p = 1; $p -lt $max; $p++) {
            if ($Sizes -contains $medium) { Run-Mpi $medium $p }   # EXP-5 / strong scaling
            Run-Mpi ($medium / $max * $p) $p                       # weak scaling: same rows per laptop
        }
    }
}
if (Test-Path "$out\failures.csv") {
    Write-Warning "$(@(Get-Content "$out\failures.csv").Count) failed attempt(s), listed in $out\failures.csv"
}
if ($givenUp) { Write-Warning "Runs with NO result: $($givenUp -join '; ')" }
Write-Host "`nDone. Next: python analyze.py results\$name"
