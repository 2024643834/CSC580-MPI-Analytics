# Prepares ONE laptop as an MPI node. Run on ALL laptops, in PowerShell as Administrator:
#   .\setup_node.ps1            set up
#   .\setup_node.ps1 -Remove    undo everything after the assignment
# Role: Node Master (Member 1 - Haris)
param([switch]$Remove)
$ErrorActionPreference = 'Stop'
$account = 'mpiuser'
$group   = 'CSC580 MPI'      # all firewall rules carry this name, so they are easy to remove
$project = Split-Path $PSScriptRoot
$mpiBin  = "$env:ProgramFiles\Microsoft MPI\Bin"

$me = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
if (-not $me.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw 'Run this in PowerShell as Administrator.'
}

if ($Remove) {
    Get-NetFirewallRule -Group $group -ErrorAction SilentlyContinue | Remove-NetFirewallRule
    if (Get-LocalUser $account -ErrorAction SilentlyContinue) { Remove-LocalUser $account }
    Write-Host 'Removed the firewall rules and the mpiuser account.'
    return
}

# 1. MS-MPI runtime
if (-not (Test-Path "$mpiBin\smpd.exe")) { throw 'MS-MPI is not installed. Run msmpisetup.exe first.' }
Write-Host "[OK] MS-MPI $((Get-Item "$mpiBin\mpiexec.exe").VersionInfo.ProductVersion)"

# 2. Same path on every laptop, because mpiexec starts the program by its full path
if ($project -ne 'C:\CSC580') { throw "Copy the whole project folder to C:\CSC580 (it is now in $project)." }
Write-Host '[OK] Project is in C:\CSC580'

# 3. Same account on every laptop: without a domain, Windows only accepts the
#    master's login if the same user name and password exist on the worker.
if (Get-LocalUser $account -ErrorAction SilentlyContinue) {
    Write-Host "[OK] Account $account already exists"
} else {
    $password = Read-Host "Password for the new account $account (the SAME on all laptops)" -AsSecureString
    New-LocalUser $account -Password $password -PasswordNeverExpires -Description 'CSC580 MPI cluster' | Out-Null
    $users = Get-LocalGroup -SID 'S-1-5-32-545'   # the built-in Users group
    Add-LocalGroupMember -Group $users -Member $account
    Write-Host "[OK] Created account $account (standard user)"
}

# 4. Firewall: open only to laptops on the same network (LocalSubnet)
Get-NetFirewallRule -Group $group -ErrorAction SilentlyContinue | Remove-NetFirewallRule
$common = @{ Group = $group; Direction = 'Inbound'; Action = 'Allow'; Profile = 'Any'; RemoteAddress = 'LocalSubnet' }
$programs = "$mpiBin\mpiexec.exe", "$mpiBin\smpd.exe",
            "$project\Zikri\bin\mpi_analytics.exe", "$project\Aiman\bin\test_distribution.exe"
foreach ($p in $programs) {
    New-NetFirewallRule @common -DisplayName "MPI $(Split-Path $p -Leaf)" -Program $p | Out-Null
}
foreach ($protocol in 'TCP', 'UDP') {
    New-NetFirewallRule @common -DisplayName "MPI $protocol Dynamic Ports" -Protocol $protocol -LocalPort '49152-65535' | Out-Null
}
New-NetFirewallRule @common -DisplayName 'MPI Ping' -Protocol ICMPv4 -IcmpType 8 | Out-Null
# An earlier "Cancel" on the Windows firewall pop-up creates Block rules, which win over Allow.
foreach ($p in $programs) {
    Get-NetFirewallApplicationFilter -Program $p -ErrorAction SilentlyContinue | Get-NetFirewallRule |
        Where-Object { $_.Action -eq 'Block' -and $_.Direction -eq 'Inbound' } | ForEach-Object {
            Write-Warning "A Block rule exists for $p ('$($_.DisplayName)'). Delete it in Windows Defender Firewall."
        }
}
Get-NetFirewallRule -Group $group | Format-Table DisplayName, Enabled, Action, Profile -AutoSize

# 5. The launch service uses the same port (8677) as "smpd -d", so it must be stopped
Stop-Service MsMpiLaunchSvc -ErrorAction SilentlyContinue
Write-Host '[OK] Port 8677 is free for smpd'

Write-Host "`nThis laptop: $env:COMPUTERNAME"
Get-NetIPAddress -AddressFamily IPv4 | Where-Object { $_.PrefixOrigin -in 'Dhcp', 'Manual' } |
    Format-Table InterfaceAlias, IPAddress, PrefixLength -AutoSize
Write-Host 'Give the Wi-Fi/Ethernet address above to Haris for hostfile.txt. Next: .\start_smpd.ps1'
