#Requires -Version 5.1
#Requires -RunAsAdministrator

function Get-ShadowCopyInfo {
    [CmdletBinding()] param()
    Get-WmiObject -Class Win32_ShadowCopy -ErrorAction SilentlyContinue |
    Select-Object Id, CreationDate, VolumeName, DeviceObject
}

function Remove-AllShadowCopies {
    [CmdletBinding()] param()

    $copies = @(Get-WmiObject -Class Win32_ShadowCopy -ErrorAction SilentlyContinue)

    if (-not $copies) {
        Write-Host "[ShadowCopies] No shadow copies found." -ForegroundColor Gray
    } else {
        # vssadmin is fastest and handles all volumes at once
        & vssadmin delete shadows /all /quiet 2>$null

        # WMI fallback for any that survive
        $copies | ForEach-Object {
            try { $_.Delete() } catch { Write-Warning "[ShadowCopies] WMI delete failed for $($_.Id): $_" }
        }

        # Verify
        $remaining = @(Get-WmiObject -Class Win32_ShadowCopy -ErrorAction SilentlyContinue)
        if ($remaining) {
            # Last resort: diskshadow script
            $ds = "$env:TEMP\ds_delete.txt"
            "DELETE SHADOWS ALL" | Set-Content $ds -Encoding ASCII
            & diskshadow /s $ds 2>$null
            Remove-Item $ds -Force -ErrorAction SilentlyContinue
        }

        $deleted = $copies.Count - (@(Get-WmiObject -Class Win32_ShadowCopy -ErrorAction SilentlyContinue)).Count
        Write-Host "[ShadowCopies] Deleted $deleted shadow copy/copies." -ForegroundColor Green
    }

    # FIX [54]: only STOP VSS/swprv for this session -- do NOT set
    # StartupType Disabled. If Enable-ShadowCopies never runs (crash, skipped
    # cleanup), leaving them Disabled permanently breaks System Restore and
    # Windows Backup. Stopped services can still be started again on demand.
    Stop-Service -Name VSS   -Force -ErrorAction SilentlyContinue
    Stop-Service -Name swprv -Force -ErrorAction SilentlyContinue
    Write-Host "[ShadowCopies] VSS and swprv stopped for this session." -ForegroundColor Cyan
}

function Enable-ShadowCopies {
    [CmdletBinding()] param()
    # FIX [54]: restore Manual start AND actively start the services so the
    # system is left in a healthy, usable state.
    Set-Service -Name VSS   -StartupType Manual -ErrorAction SilentlyContinue
    Set-Service -Name swprv -StartupType Manual -ErrorAction SilentlyContinue
    Start-Service -Name VSS   -ErrorAction SilentlyContinue
    Start-Service -Name swprv -ErrorAction SilentlyContinue
    Write-Host "[ShadowCopies] VSS and swprv restored to Manual and started." -ForegroundColor Cyan
}
