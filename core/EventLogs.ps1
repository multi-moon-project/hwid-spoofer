#Requires -RunAsAdministrator
#Requires -Version 5.1

$script:ScrubEventIds = @(7045, 7000, 7009, 6005, 6006, 4688)

function Clear-EventLogs {
    [CmdletBinding()]
    param()

    Write-Host '[*] Clearing event logs...' -ForegroundColor Cyan

    foreach ($log in @('System', 'Security', 'Application')) {
        try {
            # FIX [56]/[73]: the old export-to-XML + parse + RemoveChild of
            # fingerprint Event IDs was dead code -- the filtered XmlDocument
            # was never written back and "wevtutil cl" clears the whole log
            # anyway. It also leaked a temp file each run (GetTempFileName
            # created a .tmp, but '.xml' was appended and only the .xml was
            # removed). Removed entirely; we simply clear the ENTIRE log.
            & wevtutil cl $log 2>$null
            Write-Host "    ${log} cleared (entire log)"
        } catch {
            & wevtutil cl $log 2>$null
            Write-Host "    ${log} cleared (scrub skipped: $_)" -ForegroundColor Yellow
        }
    }

    Write-Host '[+] Event logs cleared.' -ForegroundColor Green
}
