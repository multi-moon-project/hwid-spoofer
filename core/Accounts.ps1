#Requires -RunAsAdministrator
#Requires -Version 5.1

function Clear-AccountTokens {
    [CmdletBinding()]
    param()

    Write-Host '[*] Flushing account tokens and credentials...' -ForegroundColor Cyan

    # Credential Manager via cmdkey
    # NOTE: cmdkey output is LOCALIZED -- the 'Target:' label is culture
    # dependent, so parsing it only works on English-language systems. A
    # robust implementation would enumerate via the CredRead/CredEnumerate
    # Win32 API instead.
    $targets = @('MicrosoftOffice*','Xbox*','MSA*','WindowsLive*','virtualapp/didlogical','MicrosoftAccount*')
    $cmdkeyOutput = & cmdkey /list 2>$null
    $found = $cmdkeyOutput | Where-Object { $_ -match '^\s+Target:' } |
        ForEach-Object { ($_ -split 'Target:\s*')[1].Trim() }

    $deleted = 0
    foreach ($t in $found) {
        # FIX [57]: cmdkey targets keep their type prefix
        # (e.g. "LegacyGeneric:target=virtualapp/didlogical"), so the old
        # start-anchored -like match against the bare pattern never hit.
        # Match against the substring after 'target=' (fall back to the full
        # string when there is no prefix). Delete by the FULL target name.
        if ($t -match 'target=(.+)$') { $bare = $matches[1] } else { $bare = $t }
        $matched = $targets | Where-Object { $bare -like $_ }
        if ($matched) {
            & cmdkey /delete:$t 2>$null | Out-Null
            # FIX [57]: report real deletion success instead of a blind count.
            if ($LASTEXITCODE -eq 0) {
                $deleted++
            } else {
                Write-Warning "    Failed to delete credential: $t"
            }
        }
    }
    Write-Host "    Credential Manager: $deleted entries deleted"

    # TokenBroker / Xbox folders
    $patterns = @(
        "$env:LOCALAPPDATA\Packages\Microsoft.GamingApp_*\AC\TokenBroker\Accounts\*",
        "$env:LOCALAPPDATA\Packages\Microsoft.XboxApp_*\AC\TokenBroker\Accounts\*",
        "$env:LOCALAPPDATA\Packages\Microsoft.GamingServices_*\AC\TokenBroker\Accounts\*",
        "$env:LOCALAPPDATA\Packages\Microsoft.Xbox.TCUI_*\AC\TokenBroker\Accounts\*"
    )
    foreach ($p in $patterns) {
        $items = Get-Item -Path $p -ErrorAction SilentlyContinue
        foreach ($item in $items) {
            Remove-Item -Path $item.FullName -Recurse -Force -ErrorAction SilentlyContinue
        }
    }
    Write-Host '    TokenBroker folders flushed'

    # Credential store files
    @("$env:APPDATA\Microsoft\Credentials\*","$env:LOCALAPPDATA\Microsoft\Credentials\*") | ForEach-Object {
        Remove-Item -Path $_ -Force -ErrorAction SilentlyContinue
    }
    Write-Host '    Microsoft\Credentials cleared'

    Write-Host '[+] Account tokens flushed.' -ForegroundColor Green
}
