#Requires -RunAsAdministrator
# New-RandomMac is provided by Network.ps1 (dot-sourced before this file in Spoofer.psm1)

function Set-RouterMacSpoof {
    [CmdletBinding()]
    param()

    Write-Host "[*] Flushing router/gateway ARP entries..." -ForegroundColor Cyan

    # FIX [29]: Removed the gateway static-neighbor poisoning for both gw4 and gw6.
    # It mapped the REAL default gateway to a fabricated MAC using store=active AND
    # store=persistent (IPv4) -- the persistent entry survived reboot and nothing ever
    # removed it, permanently breaking the user's internet. We now only flush the
    # learned gateway ARP entry so the correct MAC is re-learned normally. Never write
    # a persistent static neighbor for the real gateway.

    # IPv4 gateway
    $gw4 = (Get-NetRoute -DestinationPrefix '0.0.0.0/0' -ErrorAction SilentlyContinue |
        Sort-Object RouteMetric | Select-Object -First 1).NextHop

    if ($gw4) {
        & arp -d $gw4 2>$null
        Write-Host "    IPv4 GW $gw4 ARP entry flushed"
    } else {
        Write-Host "    No IPv4 default gateway found, skipping" -ForegroundColor Yellow
    }

    Write-Host "[+] Router ARP entries flushed." -ForegroundColor Green
}

function Set-UPnPIdentity {
    [CmdletBinding()]
    param()

    Write-Host "[*] Randomising UPnP/SSDP device identity..." -ForegroundColor Cyan

    $newUuid = [guid]::NewGuid().ToString()

    $targets = @(
        'HKLM:\SOFTWARE\Microsoft\UPnP Device Host',
        'HKLM:\SYSTEM\CurrentControlSet\Services\upnphost\Parameters',
        'HKLM:\SYSTEM\CurrentControlSet\Services\SSDPSRV\Parameters'
    )

    foreach ($path in $targets) {
        if (Test-Path $path) {
            # Try both common value names; ignore missing-value errors
            foreach ($name in @('UUID', 'DeviceUUID')) {
                $existing = Get-ItemProperty -Path $path -Name $name -ErrorAction SilentlyContinue
                if ($existing) {
                    Set-ItemProperty -Path $path -Name $name -Value $newUuid -Force
                    Write-Host "    $path\$name -> $newUuid"
                }
            }
        }
    }

    Restart-Service -Name 'upnphost' -Force -ErrorAction SilentlyContinue
    Write-Host "    upnphost service restarted"

    Write-Host "[+] UPnP identity randomised." -ForegroundColor Green
}

function Set-NetworkNeighborSpoof {
    [CmdletBinding()]
    param()

    Set-RouterMacSpoof
    Set-UPnPIdentity
    Clear-NetworkNeighborCache   # defined in Network.ps1
}
