#Requires -RunAsAdministrator
#Requires -Version 5.1

function Clear-ExecutionHistory {
    [CmdletBinding()]
    param()

    Write-Host '[*] Clearing execution history (Amcache + Shimcache)...' -ForegroundColor Cyan

    $amcachePath = "$env:WINDIR\AppCompat\Programs\Amcache.hve"
    $mountPoint  = 'HKLM\TempAmcache'

    & reg unload $mountPoint 2>$null | Out-Null

    if (Test-Path $amcachePath) {
        # Stop all services known to hold Amcache.hve open.
        # FIX [72]: remember which were actually running so we can restart
        # exactly those (previous code only restarted PcaSvc/AeLookupSvc,
        # leaving sysmain + DiagTrack stopped).
        $svcToStop     = @('AeLookupSvc','PcaSvc','sysmain','DiagTrack')
        $svcWasRunning = @()
        foreach ($svcName in $svcToStop) {
            $svc = Get-Service -Name $svcName -ErrorAction SilentlyContinue
            if ($svc -and $svc.Status -eq 'Running') { $svcWasRunning += $svcName }
            Stop-Service -Name $svcName -Force -ErrorAction SilentlyContinue
        }
        Start-Sleep -Milliseconds 1500

        $loaded = $false
        for ($i = 0; $i -lt 5; $i++) {
            & reg load $mountPoint $amcachePath 2>$null | Out-Null
            if ($LASTEXITCODE -eq 0) { $loaded = $true; break }
            Start-Sleep -Milliseconds 1000
        }

        if ($loaded) {
            $psMountPoint = 'HKLM:\TempAmcache'
            foreach ($sub in @('Root\InventoryApplicationFile','Root\File','Root\InventoryApplication','Root\InventoryDriverBinary')) {
                $full = Join-Path $psMountPoint $sub
                if (Test-Path $full) {
                    Get-ChildItem -Path $full -ErrorAction SilentlyContinue |
                        Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
                    Write-Host "    Purged: $sub"
                }
            }
            # FIX [30]: the PS registry provider keeps hive handles open, so
            # the unload fails (and the purge is not persisted) while success
            # was printed unconditionally. Null out key references and force
            # the GC to release the underlying handles, then retry the unload
            # and verify $LASTEXITCODE instead of assuming success.
            $full = $null; $psMountPoint = $null
            [gc]::Collect(); [gc]::WaitForPendingFinalizers(); [gc]::Collect()

            $unloaded = $false
            for ($u = 0; $u -lt 5; $u++) {
                & reg unload $mountPoint 2>$null | Out-Null
                if ($LASTEXITCODE -eq 0) { $unloaded = $true; break }
                [gc]::Collect(); [gc]::WaitForPendingFinalizers(); [gc]::Collect()
                Start-Sleep -Milliseconds 1000
            }
            if ($unloaded) {
                Write-Host '    Amcache.hve purged'
            } else {
                Write-Host '    Amcache.hve unload failed -- purge not persisted' -ForegroundColor Yellow
            }
        } else {
            Write-Host '    Amcache.hve locked -- skipping' -ForegroundColor Yellow
        }

        # FIX [72]: restart every service we actually stopped (was only
        # PcaSvc/AeLookupSvc), restoring sysmain + DiagTrack when they were up.
        foreach ($svcName in $svcWasRunning) {
            Start-Service -Name $svcName -ErrorAction SilentlyContinue
        }
    }

    # Shimcache / AppCompatCache
    $shimPath = 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\AppCompatCache'
    if (Test-Path $shimPath) {
        Remove-ItemProperty -Path $shimPath -Name 'AppCompatCache' -Force -ErrorAction SilentlyContinue
        Write-Host '    AppCompatCache (Shimcache) deleted'
    }

    Write-Host '[+] Execution history cleared.' -ForegroundColor Green
}
