# CLAUDE.md

Guidance for Claude Code (and humans) working in this repo. **Read this first.**

## What this is

A Windows **HWID spoofer**: it makes the hardware/identity fingerprints that
anti-cheat, DRM, and telemetry read come back randomized, without changing real
hardware. Everything is reversible (backup/restore). Beginner explanation (in
Indonesian) is in [PANDUAN-AWAM.md](PANDUAN-AWAM.md); user-facing overview is in
[README.md](README.md).

Scope / ethics: this is a dual-use tool intended for the owner's **own machines**
and authorized testing. Keep backup/restore working and keep destructive actions
behind explicit confirmation. Do not add detection-evasion-for-malware,
mass-targeting, or anything that only makes sense for attacking others.

## Status as of 2026-12-12 (READ BEFORE CODING)

The last session added three commits on `main`:

1. `docs:` beginner guide, `CONTRIBUTING.md`, `.gitignore`
2. `feat(core):` interactive TUI test panel (`core/SpooferTUI.ps1` + `tui.bat`)
3. `fix:` ~55 code-review fixes across core/cli/loader/driver

**These fixes were reviewed by reading only. They have NOT been built or run on
Windows.** They need real testing. The full finding list (≈55 applied, ≈22
deferred, with line references) is in
[CODE-REVIEW-FINDINGS.md](CODE-REVIEW-FINDINGS.md) — read it before touching the
driver or the hypervisor code.

**The `driver/` layer does not build yet.** `driver/cpuid.c` (the VMX CPUID shim)
uses `__declspec(naked)` + inline `__asm { ... }` (around lines 344-460). MSVC in
x64 mode does not support inline assembly, so a real WDK build fails there. See
Next steps #3. (CI does not catch this: the driver CI only runs a clang
`-fsyntax-only` pass and a CMakeLists completeness check, never a full `.sys`
build — so a green CI does not mean the driver compiles with MSVC/WDK.)

## Architecture: four layers

| Dir | Output | Mode | Handles |
|-----|--------|------|---------|
| `core/` | PowerShell 5.1 module | user-mode | MachineGuid, MAC, IPv6, ARP, event logs, Amcache, shadow copies, account tokens, file traces |
| `cli/` | `spoofer.exe` (C++) | user-mode | disk/volume/boot serials & GUIDs, NTFS `$MFT`/`$LogFile` |
| `loader/` | `loader.exe` (C++) | user-mode | loads the driver (test-signing / BYOVD / DSE), generates the random seed |
| `driver/` | `spoofer.sys` (WDM C) | kernel | SMBIOS, PCIe, GPU, EDID, RAM, USB, Bluetooth, ACPI, TPM, CPUID shim |

Idea: a random **seed** is generated once; every layer derives fake-but-stable
values from it, so reads stay consistent until the next reseed/reboot.

core/ entry point: `core/Spoofer.psm1` dot-sources the other `core/*.ps1`.
`tui.ps1` / `tui.bat` launch the interactive test panel in `core/SpooferTUI.ps1`.

## Getting started on a new machine

```powershell
git clone <your repo URL>
cd hwid-spoofer
git config user.name  "<your GitHub username>"
git config user.email "<id>+<username>@users.noreply.github.com"
```

Then open the folder in Claude Code / VS Code — this file loads automatically, so
the session starts with the status and next steps above. Run PowerShell work from
an **Administrator** prompt; do C++/driver work from an **x64 Native Tools** (or
WDK) build shell.

## Build and test on Windows (commands taken from CI — authoritative)

### core/ (no build; needs Administrator)

```powershell
Import-Module .\core\Spoofer.psm1 -Force
.\tui.bat            # interactive test panel: detect HWID, spoof one target, see PASS/FAIL
# or: Invoke-FullSpoof
```

Lint locally the way CI does (see `.github/workflows/test-core.yml`): run
`Invoke-ScriptAnalyzer` (Severity Warning,Error) over `core/*.ps1`, and
`[System.Management.Automation.Language.Parser]::ParseFile(...)` on every
`.ps1/.psm1/.psd1`.

### cli/, loader/, tools/ (C++, MSVC x64)

Open an **x64 Native Tools Command Prompt** (or run after `ilammy/msvc-dev-cmd`),
then per directory:

```cmd
cd cli
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release -G "NMake Makefiles"
cmake --build build --config Release
```

Outputs: `cli\build\spoofer.exe`, `loader\build\loader.exe`,
`tools\build\toggle.exe`, `tools\build\backup.exe`.

### driver/ (WDK) — does not build yet, see Status

Install the Windows Driver Kit first:

- **EWDK (Enterprise WDK)**: download the ISO, mount it, run `LaunchBuildEnv.cmd`
  for a self-contained build shell. No Visual Studio install needed. Simplest.
- **Or** Visual Studio 2022 with "Desktop development with C++", plus the
  matching Windows Driver Kit (WDK) and SDK.

Fix Next steps #3 before expecting a build. Note: `driver/CMakeLists.txt` is
currently used by CI only for a configure/completeness check, not a real `.sys`
link — confirm the kernel build actually emits `spoofer.sys` before relying on it
(a WDK MSBuild/`.vcxproj` path may be needed). The resulting `.sys` is unsigned:
enable test-signing (`bcdedit /set testsigning on`, reboot) and load it with
`loader.exe`. **Test only in a throwaway VM.**

## CI gotchas (what will fail a pull request)

- **PowerShell 5.1 encoding** (`lint.yml`): no em-dash `U+2014`, en-dash
  `U+2013`, or smart quotes `U+201C`/`U+201D` in any `.ps1/.psm1/.psd1`. Keep PS
  files ASCII-only. (A UTF-8 BOM is fine.)
- **markdownlint** runs on every `**/*.md`.
- **PSScriptAnalyzer** (Warning+Error) over `core/`, with these rules excluded:
  `PSAvoidUsingWriteHost`, `PSAvoidUsingEmptyCatchBlock`,
  `PSAvoidUsingPositionalParameters`,
  `PSUseShouldProcessForStateChangingFunctions`, `PSUseSingularNouns`,
  `PSAvoidUsingWMICmdlet`.
- **Export agreement**: `core/Spoofer.psd1` `FunctionsToExport` must match
  `core/Spoofer.psm1` `Export-ModuleMember -Function` exactly. Export a new core
  function in BOTH.
- **File-structure check** (`lint.yml`): every expected source file must exist;
  do not delete or rename a listed file without updating the workflow.
- **Driver CMake**: every `driver/*.c` must be listed in `driver/CMakeLists.txt`
  (new files included).

## Next steps (prioritized)

1. **Test `core/` on Windows** (Administrator). Run `tui.bat`, spoof targets one
   at a time, confirm BEFORE/AFTER/PASS/FAIL. Sanity-check the risky fixes:
   network no longer self-DoSes (ARP/gateway), VSS is not left permanently
   disabled, event logs clear last, backup/restore round-trips.
2. **Build + smoke-test `cli/`, `loader/`, `tools/`** with MSVC x64. They should
   compile; fix any warnings/errors the review fixes introduced.
3. **Unblock the driver build**: move the inline `__asm` VM-exit stub in
   `driver/cpuid.c` (approx. lines 344-460) into a separate MASM (`ml64`) `.asm`
   file and add it to `driver/CMakeLists.txt`; MSVC x64 forbids inline asm.
   (Finding 2 in CODE-REVIEW-FINDINGS.md.)
4. **Then the deferred kernel work** in CODE-REVIEW-FINDINGS.md: IRP dispatch
   architecture, CPUID/VMX hypervisor correctness, hook-unload races. These risk
   **BSOD** — test only in a throwaway VM with a kernel debugger (WinDbg),
   never on your main PC.
5. **Re-verify each applied fix** on real hardware; several are best-effort.

## Conventions

- **PowerShell**: target PS 5.1, ASCII-only, `Write-Host` is allowed. Export new
  functions in both the `.psd1` and the `.psm1`.
- **C/C++**: `/W4`; always check `NTSTATUS`/`HRESULT`/return values; bounds-check
  before dereferencing; use `BCryptGenRandom` for randomness (not `rand`).
- **Commits**: conventional prefixes (`docs:`, `feat:`, `fix:`). Commit under
  your own GitHub identity with your GitHub **noreply** email (GitHub Settings ->
  Emails) so your real email stays private. Commits before 2026-12-12 are by the
  original author `01RG0` (upstream: `github.com/01RG0/hwid-spoofer`); this repo
  started as a copy of that work — keep that attribution intact.
- See [CONTRIBUTING.md](CONTRIBUTING.md) for the full contributor guide.

## Key files

- [CODE-REVIEW-FINDINGS.md](CODE-REVIEW-FINDINGS.md) — all 77 review findings,
  applied vs deferred, with line references. Essential for driver/kernel work.
- [PANDUAN-AWAM.md](PANDUAN-AWAM.md) — plain-language guide + diagrams (ID).
- [CONTRIBUTING.md](CONTRIBUTING.md) — contributor + CI guide.
- `core/Spoofer.psm1` — module entry; `core/SpooferTUI.ps1` — the test panel.
- `tui.bat` / `tui.ps1` — auto-elevating launcher for the test panel.
