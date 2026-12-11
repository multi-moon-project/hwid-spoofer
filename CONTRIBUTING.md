# Contributing

Thanks for your interest in improving HWID Spoofer. This guide covers how the
project is laid out, how to get a change accepted, and — most importantly — how
to pass the CI checks that run on every pull request.

---

## Project layout

The project is split into four independent layers. A change usually touches only
one of them.

| Folder | Language | Build needed | What lives here |
|--------|----------|--------------|-----------------|
| `core/` | PowerShell 5.1 | No | Registry, MAC, event logs, cache, account tokens |
| `cli/` | C++ (WinAPI) | CMake + MSVC | Storage serials, volume/boot GUIDs, MFT |
| `driver/` | C (WDM) | CMake + WDK | Firmware: SMBIOS, UEFI, TPM, GPU, RAM, USB, etc. |
| `loader/` | C++ | CMake + MSVC | Loads the kernel driver |

See `README.md` for full build instructions per layer.

---

## Before you open a pull request

1. **Keep changes focused.** One logical change per PR. A docs fix and a driver
   fix should be two PRs.
2. **Match the existing style.** Look at neighbouring files before adding code.
3. **Run the relevant checks locally** (see below) so CI passes on the first try.
4. **Write a clear PR description:** what changed, why, and how you tested it.

---

## CI checks (what runs on every PR)

The workflows in `.github/workflows/` must all pass. Here is how to satisfy each
one *before* pushing.

### 1. Markdown lint (`lint.yml` → `markdown`)

All `**/*.md` files are linted with markdownlint using `.markdownlint.json`.
Run it locally:

```bash
npx markdownlint-cli2 "**/*.md"
```

### 2. PowerShell 5.1 encoding traps (`lint.yml` → `ps-encoding`)

Windows PowerShell 5.1 chokes on certain Unicode characters in `.ps1` / `.psm1`
/ `.psd1` files. **Do not** use any of these in PowerShell source:

- Em-dash `—` (U+2014)
- En-dash `–` (U+2013)
- Smart quotes `“` `”` (U+201C / U+201D)

Use plain ASCII `-`, `--`, and straight quotes `"` instead. (These characters
are fine in Markdown — the check only scans PowerShell files.)

### 3. PowerShell lint + syntax (`test-core.yml`)

`core/` is checked with PSScriptAnalyzer and parsed for syntax errors. The
manifest (`Spoofer.psd1`) and module (`Spoofer.psm1`) export lists must agree.
If you **add or rename an exported function**, update *both*:

- `FunctionsToExport` in `core/Spoofer.psd1`
- the `Export-ModuleMember -Function @( ... )` block in `core/Spoofer.psm1`

Run the analyzer locally (on Windows with PowerShell):

```powershell
Install-Module PSScriptAnalyzer -Scope CurrentUser
Invoke-ScriptAnalyzer -Path core\ -Recurse -Severity Warning,Error
```

### 4. Expected files present (`lint.yml` → `file-structure`)

CI verifies a fixed list of source files exists. If you **add a new source
file** to a layer, add its path to the `required=(...)` list in
`.github/workflows/lint.yml`. If you **remove** one, delete it from that list.

### 5. Native builds (`test-cli.yml`, `test-driver.yml`, `test-loader.yml`)

These compile the C/C++ layers on Windows. If you touch `cli/`, `loader/`, or
`driver/`, make sure your code still builds (see `README.md`). Driver changes
require the WDK matching the Windows SDK version.

---

## Commit messages

Keep the subject line short and in the imperative mood, e.g.:

```
Fix NetBT crash on adapters with no bound address
```

Add a body if the change needs explanation.

---

## Reporting bugs / ideas

Open a GitHub issue describing the problem, your Windows version, which layer is
involved, and steps to reproduce. For driver issues, include whether test
signing, BYOVD, or DSE patching was used.

---

## Scope and responsible use

This tool is for use on **hardware you own**, for legitimate purposes such as
privacy, security research, and testing your own systems. Please keep
contributions aligned with that scope.
