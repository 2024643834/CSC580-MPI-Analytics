# Starts the MPI process manager (smpd) as mpiuser in a new window.
# Run on ALL laptops, the master too, and leave the new window open.
# Role: Node Master (Member 1 - Haris)
if (Get-NetTCPConnection -LocalPort 8677 -State Listen -ErrorAction SilentlyContinue) {
    Write-Host 'Something is already listening on port 8677.'
    if ((Get-Service MsMpiLaunchSvc -ErrorAction SilentlyContinue).Status -eq 'Running') {
        Write-Host 'It is the MS-MPI Launch Service. Stop it as Administrator: Stop-Service MsMpiLaunchSvc'
    } else {
        Write-Host 'smpd is probably running already.'
    }
    exit 1
}
# smpd is found through PATH, which the MS-MPI installer sets for every user.
runas "/user:$env:COMPUTERNAME\mpiuser" "smpd -d"
