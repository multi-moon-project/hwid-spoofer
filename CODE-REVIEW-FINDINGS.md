# Code Review — Findings & Fixes

A multi-pass review of the HWID Spoofer surfaced 77 verified issues across the
driver, CLI, loader, and PowerShell layers. This document records what was
**fixed in this pass** and what is **deliberately deferred** (needs a Windows
build + kernel testing, or a redesign that should not be done blind).

> **Important:** the fixes were written and reviewed on macOS, which cannot
> build the C/C++/driver layers. Everything here must be compiled and tested on
> Windows (the driver needs the WDK) before it is relied on. Nothing in the
> driver layer has been run.

Severity: **critical** = BSOD / unbootable / data loss; **high** = crash on a
plausible path, security hole, or the spoof silently does nothing (real HWID
still exposed); **medium/low** = correctness/robustness.

---

## Fixed in this pass

### loader/ (user-mode)

| Finding | File | Fix |
|--------|------|-----|
| 28 (high) | `testsign.cpp` | `bcdedit` was run via `cmd.exe` with no `/c`, so it never executed yet reported success — test signing was a silent no-op. Now calls `bcdedit.exe` directly. |
| 71 (low) | `scm.cpp` | Driver path is normalized with `GetFullPathNameW` (SCM resolves relative paths under System32) and existence-checked. |
| 52 (medium) | `scm.cpp` | `UnloadDriver` no longer returns success unconditionally; it reports failure when stop/delete fail (ignoring the benign already-stopped case). |
| 53 (medium) | `byovd.cpp` | `GetNtHeaders` now validates buffer size before dereferencing PE headers; section copy bounds-checks raw/virtual ranges. |

### cli/ (user-mode)

| Finding | File | Fix |
|--------|------|-----|
| 7 (critical) | `volume.cpp` | `SpoofSystemVolumeGuid` rewrote the **system/OS partition GPT GUID online with no backup** → unbootable. **Disabled by default** behind a boot-safety guard; re-enabling needs backup + opt-in + BCD repair. |
| 24 (high) | `volume.cpp` | Volume device path was built as `\\.\` (empty) so serials were never written. Fixed to `\\.\C:` and the write result is checked. |
| 47 (medium) | `volume.cpp` | Removed the invalid `uniqueid volume` diskpart step (always failed); the GPT IOCTL path is the real mechanism and now reports honestly. |
| 25 (high) | `storage.cpp` | Device→Enum-key match was inverted (substring of `\\.\PhysicalDriveN`) so no serial was ever written. Replaced with a correct drive-number mapping via `SetupDi` + `IOCTL_STORAGE_GET_DEVICE_NUMBER`; missing keys now report failure. |
| 48 (medium) | `storage.cpp` | `RestoreStorageSerials` was a no-op returning success. Now captures original values per drive before overwriting and writes them back on restore. |
| 67/68 (low) | `storage.cpp` | Model/firmware RNG uses `BCryptGenRandom` (was `srand(GetTickCount64())`, correlated); enumeration uses `continue` not `break` so drive-number gaps don't stop the scan. |
| 26 (high) | `mac.cpp` | MAC spoof always wrote to the first class subkey (wrong NIC). Now selects the subkey whose `NetCfgInstanceId` matches the device. |
| 49/50/70 (med) | `mac.cpp` | Query buffer zero-init + type-checked; virtual/VPN adapters skipped (PCI/USB only, honor `DN_NO_DISABLE`); `GenerateRandomMac` checks the RNG. |
| 51 (medium) | `backup.cpp` | `RestoreBackup` accumulates per-operation success instead of always returning true. |
| 27 (high, partial) | `backup.cpp` | Added an explicit WARNING listing the layers the backup does **not** cover (full coverage deferred). |
| 34/46 (med) | `mft.cpp` | Removed the blind `FSCTL_SET_ZERO_DATA` (could corrupt the live volume) and the no-op in-memory timestamp edit; these now report honestly instead of faking success. |
| 66 (low) | `bootguid.cpp` | No longer keys on the localized `identifier` label; scans every line for a raw GUID. |
| 70 (low) | `registry.cpp` | `BCryptGenRandom` return values checked before use. |

### core/ (PowerShell)

| Finding | File | Fix |
|--------|------|-----|
| 29/32 (high) | `UPnP.ps1`, `Network.ps1` | Removed the gateway ARP poisoning that pinned the real default gateway to a random MAC (persistent) — it **cut off all internet** with no cleanup. Now only flushes the cache. |
| 31 (high) | `SpooferTUI.ps1` | File was empty → `Start-SpooferTUI` undefined → TUI dead. Implemented a working ASCII menu. |
| 30 (high) | `Amcache.ps1` | Forces GC to release hive handles, retries `reg unload`, and checks the result instead of always printing success. |
| 54 (medium) | `ShadowCopies.ps1` | VSS/swprv are **stopped** for the session, not set `Disabled` (which permanently broke System Restore if restore never ran). |
| 35 (medium) | `Enum.ps1` | No longer deletes present devices: uses the correct `0x2` removed-bit, drops the `$noService` trigger, skips `ROOT\`/`SWD\`/`DISPLAY\`, surfaces failures. |
| 55 (medium) | `Spoofer.psm1` | Event-log clear moved to the **last** step so later steps don't repopulate the cleared log. |
| 56/73 (med) | `EventLogs.ps1` | Removed the dead export/parse scrub and its temp-file leak; documents that the whole log is cleared. |
| 57 (medium) | `Accounts.ps1` | Credential match now compares the part after `target=` (was start-anchored against the type prefix, so most were never deleted); reports real deletion results. |
| 72 (low) | `Amcache.ps1` | Restarts `sysmain`/`DiagTrack` (only the ones that were running), not just two services. |
| 36 (medium) | `toggle.ps1` | Session status reads the real `session.json` (was a registry flag nothing writes, so status was always OFF). |
| 37/58/59 (med) | `Backup.ps1` | Snapshot now captures + restores `DigitalProductId`/`DigitalProductId4`, the computer name, and `InstallTime` (QWord). |
| 74 (low) | `Registry.ps1` | MountedDevices wipe restricted to `\??\Volume…` entries, preserving `\DosDevices\` drive-letter assignments. |
| 77 (nit) | `HwidScan.ps1` | Guards the empty-file `$buf[0..-1]` index. |

### driver/ (kernel — self-contained fixes only; **untested**)

| Finding | File | Fix |
|--------|------|-----|
| 9 (high) | `usbcache.c` | `ZwDeleteKey` result is checked (an Enum key with subkeys can't be deleted) so the restart loop can no longer spin forever and hang boot; added an iteration cap. |
| 39 (medium) | `cpuid.c` | Added the missing forward declarations (AMD/SVM path wouldn't compile). **Only** declarations — no hypervisor logic touched. |
| 64 (low) | `seeds.c` | `ReadRegSz` now guarantees NUL-termination. |
| 41 (medium) | `smbios.c` | Added SMBIOS **Type 17** (per-DIMM serial) spoofing. |
| 42 (medium) | `edid.c` | EDID scan checks every byte offset (was 128-byte-aligned only). |
| 43 (medium) | `gpu.c` | Fixed a loop bound that skipped vendor strings near the buffer end. |
| 40 (medium) | `acpi.c` | `WriteNvramVars` firmware writes wrapped in `__try/__except` (a firmware fault could BSOD at load). |
| 21 (high) | `raidunit.c` | Wide seed converted to ASCII before writing the serial field (the `(PCHAR)` cast truncated it to one char). |
| 19/20/44/60 | `pcie/audio/usb/bluetooth.c` | `IoSetDevicePropertyData` / `IoGetDeviceProperty` return values are checked + logged, so silent no-op patches are now visible. |
| 76 (nit) | `bluetooth.c` | Removed a dead spinlock around an immutable seed read. |

---

## Deferred — needs a Windows build + kernel testing, or a redesign

These were **intentionally not changed** in this pass. They are either
architecture-level driver work that must not be done without the ability to
compile and test a kernel driver (wrong fixes here BSOD the machine), or
features that need separate design.

### Driver architecture (highest priority, currently blocking)

- **IRP dispatch architecture (findings 1, 3, 4, 5, 10, 11) — critical.**
  `driver.c` never installs a generic dispatcher, and `gpu.c`/`edid.c` each
  overwrite the shared `MajorFunction` table of one driver object. Filter
  devices therefore route IRPs to the wrong handler, dereference a mis-cast
  `LowerDevice` (offset 0), and recurse into themselves → kernel stack overflow
  (BSOD), or NULL-deref when the control device is opened. **Until this is
  redesigned, most driver filters either BSOD or never run** (so several of the
  "fixed" driver items above are correct but dormant). Needs: one real
  dispatcher that routes by device, a common `LowerDevice` field at a fixed
  offset in every filter extension, and `MajorFunction` set once in `driver.c`
  after all init.
- **CPUID / VMX & SVM hypervisor (findings 2, 8, 12, 13, 14, 15, 33, 38) —
  critical/high.** `cpuid.c` uses `__declspec(naked)` + inline `__asm`, which
  **MSVC x64 does not support — the file will not compile** as-is. Even if it
  did: no `GUEST_RIP/RSP`/`VMCLEAR` (VMLAUNCH fails), only EAX patched on the
  SVM path, segment-base truncation, an unload path that hangs a core, and
  processor-count/targeting bugs. A correct hypervisor needs a separate
  hand-written MASM entry stub and careful per-CPU bring-up/teardown.
- **Hook install/uninstall SMP safety & in-flight drain (findings 16, 17, 22)
  — high.** The NtQSI inline hook and the mountmgr dispatch hook are torn down
  without draining in-flight callers or synchronizing the patch across CPUs, so
  driver unload can execute freed code → BSOD. Needs IPI/`KeGenericCallDpc` for
  the patch and a reference-count/grace-period drain before freeing.
- **`raidunit.c` offset applied to foreign extensions (45)** and
  **`FindStorportBase` sizing (62)**, **`tpm.c` IOCTL block-vs-parse (63)**,
  **`nic.c` blind MAC scan (23)** — all depend on storport/NDIS/TPM internals
  that can only be validated on Windows; several are currently silent no-ops
  (the registry/other fallbacks still apply).
- **XOR suffix patching is self-inverting (61)** — a second device arrival can
  revert the spoof. Needs seed-derived overwrite or a per-device "already
  patched" marker.

### User-mode / PowerShell (feature work)

- **Backup/restore full coverage (27)** — MountedDevices, volume GUIDs, volume
  serials, boot GUIDs and MFT are still not captured/reverted (a warning is now
  printed). Needs a designed, tested backup schema.
- **Real `$LogFile`/`$MFT` write-back (34, 46)** — requires parsing data runs
  (VCN→LCN) and raw volume writes; dangerous, left unimplemented.
- **IPv6 temporary-address regeneration (69)** and **one-way IPv6 policy
  change (75)** — documented; no untested interface reset added.
- **Audio/Bluetooth/USB property patching (20, 44, 60)** — the writes target
  read-only or wrong-level properties; they now log failure, but patching at
  the real source (bus/PDO) is deferred.

### Not a bug (refuted during verification)

- `smbios.c` `MmBuildMdlForNonPagedPool` on an image address — the technique is
  correct for a resident image section.
- `ram.c` SPD block-read range math — behaves correctly for in-range serial
  bytes.
