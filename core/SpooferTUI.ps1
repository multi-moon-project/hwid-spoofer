# Interactive terminal test panel for the HWID Spoofer core layer.
#
# Launched by tui.ps1 (Import-Module Spoofer.psm1 -> dot-source this -> call
# Start-SpooferTUI). Pure Windows PowerShell 5.1, ASCII only, no install needed.
#
# Design goals (beginner-friendly, test one target at a time):
#   - Detect the machine's current HWID fingerprint (read-only).
#   - Let the user pick exactly which target(s) to spoof.
#   - For each applied target: show BEFORE -> AFTER -> PASS/FAIL so it is
#     obvious whether the spoof actually worked on THIS device.

# ---- small helpers -------------------------------------------------------

function Format-TuiValue {
    param($Value)
    if ($null -eq $Value) { return 'N/A' }
    if ($Value -is [array]) {
        $Value = ($Value | Where-Object { $_ -ne $null -and "$_".Trim() -ne '' }) -join '; '
    }
    $s = "$Value".Trim()
    if ($s -eq '') { return 'N/A' }
    return $s
}

function Read-TuiTarget {
    param($Target)
    try { return (Format-TuiValue (& $Target.Read)) } catch { return 'N/A' }
}

function Write-TuiTrunc {
    param([string]$Text, [int]$Max = 46)
    if ($Text.Length -gt $Max) { return $Text.Substring(0, $Max - 3) + '...' }
    return $Text
}

# ---- target definitions --------------------------------------------------

function Get-TuiSpoofTargets {
    # Targets this PowerShell layer can actually change, in a sensible order.
    @(
        @{ Name = 'MachineGuid'; Layer = 'core'; Destructive = $false; Expect = 'changed'; Note = ''
            Read  = { (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Cryptography' -Name 'MachineGuid' -ErrorAction SilentlyContinue).MachineGuid }
            Apply = { Set-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Cryptography' -Name 'MachineGuid' -Value ([guid]::NewGuid().ToString()) -Type String -Force } }

        @{ Name = 'HwProfileGuid'; Layer = 'core'; Destructive = $false; Expect = 'changed'; Note = ''
            Read  = { (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\IDConfigDB\Hardware Profiles\0001' -Name 'HwProfileGuid' -ErrorAction SilentlyContinue).HwProfileGuid }
            Apply = { Set-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\IDConfigDB\Hardware Profiles\0001' -Name 'HwProfileGuid' -Value ('{' + [guid]::NewGuid().ToString() + '}') -Type String -Force } }

        @{ Name = 'ProductId'; Layer = 'core'; Destructive = $false; Expect = 'changed'; Note = ''
            Read  = { (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion' -Name 'ProductId' -ErrorAction SilentlyContinue).ProductId }
            Apply = {
                $pid5 = '{0:D5}-{1:D3}-{2:D7}-{3:D5}' -f (Get-Random -Max 100000), (Get-Random -Max 1000), (Get-Random -Max 10000000), (Get-Random -Max 100000)
                Set-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion' -Name 'ProductId' -Value $pid5 -Type String -Force } }

        @{ Name = 'MAC Address (all NICs)'; Layer = 'core'; Destructive = $false; Expect = 'changed'; Note = 'Adapter di-reset otomatis; jika gagal reset, efek setelah reconnect/reboot.'
            Read  = { (Get-NetAdapter -Physical -ErrorAction SilentlyContinue | Where-Object { $_.Status -ne 'Not Present' } | ForEach-Object { "$($_.Name)=$($_.MacAddress)" }) -join '; ' }
            Apply = { Set-MacAddresses } }

        @{ Name = 'Computer Name'; Layer = 'core'; Destructive = $false; Expect = 'changed'; Note = 'Butuh reboot untuk efek penuh.'
            Read  = { (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\ComputerName\ComputerName' -Name 'ComputerName' -ErrorAction SilentlyContinue).ComputerName }
            Apply = { Set-ComputerIdentity } }

        @{ Name = 'IPv6 Temporary Addresses'; Layer = 'core'; Destructive = $false; Expect = 'enabled'; Note = ''
            Read  = { (Get-NetIPv6Protocol -ErrorAction SilentlyContinue).UseTemporaryAddresses }
            Apply = { Set-IPv6Temporary } }

        @{ Name = 'Event Logs (WIPE)'; Layer = 'core'; Destructive = $true; Expect = 'decreased'; Note = 'Menghapus SELURUH log System/Security/Application.'
            Read  = { [string]((Get-WinEvent -ListLog System, Security, Application -ErrorAction SilentlyContinue | Measure-Object -Property RecordCount -Sum).Sum) }
            Apply = { Clear-EventLogs } }

        @{ Name = 'Shadow Copies (DELETE)'; Layer = 'core'; Destructive = $true; Expect = 'decreased'; Note = 'Menghapus restore point / VSS snapshot.'
            Read  = { [string](@(Get-CimInstance Win32_ShadowCopy -ErrorAction SilentlyContinue).Count) }
            Apply = { Remove-AllShadowCopies } }

        @{ Name = 'Execution History (Amcache)'; Layer = 'core'; Destructive = $true; Expect = 'info'; Note = 'Verifikasi manual (hive).'
            Read  = { 'n/a (manual)' }
            Apply = { Clear-ExecutionHistory } }

        @{ Name = 'Device Enum cleanup'; Layer = 'core'; Destructive = $true; Expect = 'info'; Note = 'Hanya menghapus entri device yang bertanda removed.'
            Read  = { 'n/a (manual)' }
            Apply = { Clear-DeviceEnum } }

        @{ Name = 'Account Tokens'; Layer = 'core'; Destructive = $true; Expect = 'info'; Note = 'Menghapus kredensial cache (Xbox/Office/MSA).'
            Read  = { 'n/a (manual)' }
            Apply = { Clear-AccountTokens } }

        @{ Name = 'Filesystem Traces'; Layer = 'core'; Destructive = $true; Expect = 'info'; Note = 'Menghapus file jejak di AppData/Temp/Prefetch.'
            Read  = { 'n/a (manual)' }
            Apply = { Clear-Traces } }

        @{ Name = 'ARP Cache flush'; Layer = 'core'; Destructive = $false; Expect = 'info'; Note = ''
            Read  = { 'n/a (manual)' }
            Apply = { Clear-ArpCache } }
    )
}

function Get-TuiDetectExtras {
    # Read-only inventory of identifiers this PowerShell layer CANNOT change
    # (they need the cli/ binary or the kernel driver). Shown for awareness.
    @(
        @{ Name = 'SMBIOS UUID';      Layer = 'driver'; Read = { (Get-CimInstance Win32_ComputerSystemProduct -ErrorAction SilentlyContinue).UUID } }
        @{ Name = 'BIOS Serial';      Layer = 'driver'; Read = { (Get-CimInstance Win32_BIOS -ErrorAction SilentlyContinue).SerialNumber } }
        @{ Name = 'Baseboard Serial'; Layer = 'driver'; Read = { (Get-CimInstance Win32_BaseBoard -ErrorAction SilentlyContinue).SerialNumber } }
        @{ Name = 'CPU ProcessorId';  Layer = 'driver'; Read = { (Get-CimInstance Win32_Processor -ErrorAction SilentlyContinue | Select-Object -First 1).ProcessorId } }
        @{ Name = 'GPU';              Layer = 'driver'; Read = { (Get-CimInstance Win32_VideoController -ErrorAction SilentlyContinue | ForEach-Object { $_.Name }) -join '; ' } }
        @{ Name = 'TPM';              Layer = 'driver'; Read = { try { $t = Get-Tpm -ErrorAction Stop; "present=$($t.TpmPresent) ready=$($t.TpmReady)" } catch { 'N/A' } } }
        @{ Name = 'Disk Serials';     Layer = 'cli';    Read = { (Get-CimInstance Win32_DiskDrive -ErrorAction SilentlyContinue | ForEach-Object { $_.SerialNumber }) -join '; ' } }
        @{ Name = 'Volume Serials';   Layer = 'cli';    Read = { (Get-CimInstance Win32_LogicalDisk -ErrorAction SilentlyContinue | Where-Object { $_.VolumeSerialNumber } | ForEach-Object { "$($_.DeviceID)$($_.VolumeSerialNumber)" }) -join '; ' } }
    )
}

# ---- actions -------------------------------------------------------------

function Invoke-TuiSpoofOne {
    param($Target)

    Write-Host ''
    Write-Host ("--- Target: {0}  [{1}]" -f $Target.Name, $Target.Layer) -ForegroundColor Cyan
    $before = Read-TuiTarget $Target
    Write-Host ("  Sebelum : {0}" -f $before)
    if ($Target.Note) { Write-Host ("  Catatan : {0}" -f $Target.Note) -ForegroundColor DarkYellow }

    if ($Target.Destructive) {
        Write-Host '  *** OPERASI DESTRUKTIF (menghapus data) ***' -ForegroundColor Red
        $ans = Read-Host "  Ketik 'YES' (huruf besar) untuk lanjut, lainnya batal"
        if ($ans -cne 'YES') { Write-Host '  Dibatalkan.' -ForegroundColor Yellow; return }
    } else {
        $ans = Read-Host "  Terapkan spoof untuk target ini? (y/N)"
        if ($ans -notmatch '^(y|Y)') { Write-Host '  Dibatalkan.' -ForegroundColor Yellow; return }
    }

    try {
        & $Target.Apply
    } catch {
        Write-Host ("  [ERROR] {0}" -f $_) -ForegroundColor Red
        return
    }

    Start-Sleep -Milliseconds 300
    $after = Read-TuiTarget $Target
    if ($Target.Expect -ne 'info') { Write-Host ("  Sesudah : {0}" -f $after) }

    switch ($Target.Expect) {
        'changed' {
            if ($after -ne 'N/A' -and $after -ne $before) { Write-Host '  Hasil   : PASS (nilai berubah)' -ForegroundColor Green }
            else { Write-Host '  Hasil   : FAIL (nilai tidak berubah)' -ForegroundColor Red }
        }
        'enabled' {
            if ("$after" -match 'Enabled') { Write-Host '  Hasil   : PASS (aktif)' -ForegroundColor Green }
            else { Write-Host '  Hasil   : FAIL (belum aktif)' -ForegroundColor Red }
        }
        'decreased' {
            $b = 0; $a = 0
            [void][int]::TryParse("$before", [ref]$b)
            [void][int]::TryParse("$after", [ref]$a)
            if ($a -lt $b) { Write-Host ("  Hasil   : PASS ({0} -> {1})" -f $b, $a) -ForegroundColor Green }
            else { Write-Host ("  Hasil   : CEK MANUAL ({0} -> {1})" -f $b, $a) -ForegroundColor Yellow }
        }
        default {
            Write-Host '  Hasil   : SELESAI (verifikasi manual)' -ForegroundColor Green
        }
    }
}

function Show-TuiFullDetect {
    param($SpoofTargets, $DetectExtras)
    Write-Host ''
    Write-Host '==================== DETEKSI HWID LOKAL ====================' -ForegroundColor Magenta
    Write-Host 'Layer = lapisan yang bisa mengubah nilai ini:' -ForegroundColor DarkGray
    Write-Host '  core   = bisa diubah dari panel ini (PowerShell)' -ForegroundColor DarkGray
    Write-Host '  cli    = perlu spoofer.exe (build cli/)' -ForegroundColor DarkGray
    Write-Host '  driver = perlu driver kernel (build driver/)' -ForegroundColor DarkGray
    Write-Host ''
    $fmt = "{0,-28}{1,-8}{2}"
    Write-Host ($fmt -f 'IDENTIFIER', 'LAYER', 'NILAI SEKARANG') -ForegroundColor White
    Write-Host ('-' * 60) -ForegroundColor DarkGray
    foreach ($t in $SpoofTargets) {
        if ($t.Expect -eq 'info') { continue } # skip non-readable action-only rows
        $v = Write-TuiTrunc (Read-TuiTarget $t) 40
        Write-Host ($fmt -f (Write-TuiTrunc $t.Name 27), $t.Layer, $v)
    }
    foreach ($t in $DetectExtras) {
        $v = Write-TuiTrunc (Read-TuiTarget $t) 40
        $color = if ($t.Layer -eq 'core') { 'Gray' } else { 'DarkGray' }
        Write-Host ($fmt -f (Write-TuiTrunc $t.Name 27), $t.Layer, $v) -ForegroundColor $color
    }
    Write-Host ('-' * 60) -ForegroundColor DarkGray
    Write-Host 'Baris cli/driver di atas hanya DETEKSI; panel ini tidak mengubahnya.' -ForegroundColor DarkYellow
}

function Invoke-TuiBackup {
    Write-Host ''
    Write-Host '[*] Membuat backup identitas...' -ForegroundColor Cyan
    try {
        Export-IdentitySnapshot | Out-Null
        $dir = "$env:ProgramData\HwidSpoofer"
        $latest = Get-ChildItem -Path $dir -Filter 'backup-*.json' -ErrorAction SilentlyContinue |
            Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($latest) { Write-Host ("[+] Backup tersimpan: {0}" -f $latest.FullName) -ForegroundColor Green }
        else { Write-Host '[+] Backup selesai.' -ForegroundColor Green }
    } catch { Write-Host ("[ERROR] Backup gagal: {0}" -f $_) -ForegroundColor Red }
}

function Invoke-TuiRestore {
    Write-Host ''
    $dir = "$env:ProgramData\HwidSpoofer"
    $latest = Get-ChildItem -Path $dir -Filter 'backup-*.json' -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $latest) { Write-Host '[!] Tidak ada file backup ditemukan.' -ForegroundColor Yellow; return }
    Write-Host ("[*] Restore dari: {0}" -f $latest.FullName) -ForegroundColor Cyan
    $ans = Read-Host "  Lanjut restore? (y/N)"
    if ($ans -notmatch '^(y|Y)') { Write-Host '  Dibatalkan.' -ForegroundColor Yellow; return }
    try { Import-IdentitySnapshot -Path $latest.FullName } catch { Write-Host ("[ERROR] {0}" -f $_) -ForegroundColor Red }
}

# ---- main loop -----------------------------------------------------------

function Start-SpooferTUI {
    [CmdletBinding()]
    param()

    $spoofTargets = Get-TuiSpoofTargets
    $detectExtras = Get-TuiDetectExtras

    while ($true) {
        Clear-Host
        Write-Host '====================================================' -ForegroundColor Magenta
        Write-Host '  HWID Spoofer -- Panel Uji Interaktif' -ForegroundColor Magenta
        Write-Host '====================================================' -ForegroundColor Magenta
        $status = 'NONAKTIF (tanpa sesi)'
        try {
            $sf = "$env:ProgramData\HwidSpoofer\session.json"
            if (Test-Path $sf) {
                $st = Get-Content $sf -Raw | ConvertFrom-Json
                $status = if ($st.active) { 'AKTIF (ter-spoof)' } else { 'NONAKTIF' }
            }
        } catch { }
        Write-Host ("  Status sesi: {0}" -f $status) -ForegroundColor DarkGray
        Write-Host ''
        Write-Host 'Pilih target yang mau di-spoof (uji satu-satu, lihat PASS/FAIL):' -ForegroundColor White
        Write-Host ''

        for ($i = 0; $i -lt $spoofTargets.Count; $i++) {
            $t = $spoofTargets[$i]
            $cur = Write-TuiTrunc (Read-TuiTarget $t) 40
            $num = ('{0,2}' -f ($i + 1))
            $flag = if ($t.Destructive) { ' !' } else { '  ' }
            $line = "{0}){1} {2,-28} {3}" -f $num, $flag, (Write-TuiTrunc $t.Name 27), $cur
            if ($t.Destructive) { Write-Host $line -ForegroundColor DarkYellow } else { Write-Host $line }
        }

        Write-Host ''
        Write-Host '  A) Deteksi HWID lengkap        B) Backup dulu (disarankan)' -ForegroundColor Cyan
        Write-Host '  R) Restore dari backup         Q) Keluar' -ForegroundColor Cyan
        Write-Host '  ( ! = destruktif / menghapus data )' -ForegroundColor DarkYellow
        Write-Host ''
        $choice = (Read-Host 'Ketik nomor (mis. 1 atau 1,4,6) / A / B / R / Q').Trim()

        if ($choice -eq '') { continue }
        switch -Regex ($choice) {
            '^[Qq]$' { return }
            '^[Aa]$' { Show-TuiFullDetect $spoofTargets $detectExtras; Write-Host ''; Read-Host 'Tekan Enter untuk kembali' | Out-Null }
            '^[Bb]$' { Invoke-TuiBackup; Write-Host ''; Read-Host 'Tekan Enter untuk kembali' | Out-Null }
            '^[Rr]$' { Invoke-TuiRestore; Write-Host ''; Read-Host 'Tekan Enter untuk kembali' | Out-Null }
            default {
                $nums = $choice -split '[,\s]+' | Where-Object { $_ -match '^\d+$' }
                if (-not $nums) { Write-Host '[!] Input tidak dikenal.' -ForegroundColor Yellow; Start-Sleep -Milliseconds 800; continue }
                foreach ($n in $nums) {
                    $idx = [int]$n - 1
                    if ($idx -ge 0 -and $idx -lt $spoofTargets.Count) {
                        Invoke-TuiSpoofOne $spoofTargets[$idx]
                    } else {
                        Write-Host ("[!] Nomor di luar jangkauan: {0}" -f $n) -ForegroundColor Yellow
                    }
                }
                Write-Host ''
                Read-Host 'Tekan Enter untuk kembali ke menu' | Out-Null
            }
        }
    }
}
