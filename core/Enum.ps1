#Requires -RunAsAdministrator

function Clear-DeviceEnum {
    [CmdletBinding()]
    param()

    Write-Host "[*] Purging disconnected device entries from Enum..." -ForegroundColor Cyan

    $enumRoot = 'HKLM:\SYSTEM\CurrentControlSet\Enum'
    $removed  = 0
    $skipped  = 0

    # FIX [35]: skip pseudo/virtual enumerators -- ROOT\ (software/legacy
    # devices), SWD\ (software device enumerator) and DISPLAY\ hold present,
    # in-use entries that must never be pruned.
    $skipBuses = @('ROOT','SWD','DISPLAY')

    # Walk bus classes (USB, PCI, HID, etc.)
    Get-ChildItem -Path $enumRoot -ErrorAction SilentlyContinue | ForEach-Object {
        $busKey = $_
        if ($skipBuses -contains $busKey.PSChildName) { return }
        Get-ChildItem -Path $busKey.PSPath -ErrorAction SilentlyContinue | ForEach-Object {
            $deviceKey = $_
            Get-ChildItem -Path $deviceKey.PSPath -ErrorAction SilentlyContinue | ForEach-Object {
                $instanceKey = $_
                try {
                    $props = Get-ItemProperty -Path $instanceKey.PSPath -ErrorAction Stop

                    # FIX [35]: CONFIGFLAG_REMOVED is 0x2, NOT 0x08 (the old
                    # code masked the wrong bit). Also dropped the $noService
                    # trigger entirely: many present devices legitimately have
                    # no Service value, so keying on it deleted working
                    # hardware. Only remove entries explicitly flagged removed;
                    # prefer deleting nothing over deleting a present device.
                    $hasConfigFlags = [bool]$props.PSObject.Properties['ConfigFlags']
                    $configFlags    = if ($hasConfigFlags) { [int]$props.ConfigFlags } else { 0 }

                    if ($hasConfigFlags -and ($configFlags -band 0x2)) {
                        # FIX [35]: surface delete failures instead of swallowing
                        # them with -ErrorAction SilentlyContinue.
                        try {
                            Remove-Item -Path $instanceKey.PSPath -Recurse -Force -ErrorAction Stop
                            $removed++
                        } catch {
                            Write-Warning "    Failed to remove $($instanceKey.PSChildName): $_"
                            $skipped++
                        }
                    } else {
                        $skipped++
                    }
                } catch {
                    $skipped++
                }
            }
        }
    }

    Write-Host "    Removed: $removed device entries, kept: $skipped active"
    Write-Host "[+] Device enum pruned." -ForegroundColor Green
}
