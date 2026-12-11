#include "volume.h"
#include <windows.h>
#include <winioctl.h>
#include <bcrypt.h>
#include <stdio.h>
#include <string>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

static std::wstring GetSystemVolume() {
    wchar_t sysDrive[16];
    DWORD len = GetEnvironmentVariableW(L"SystemDrive", sysDrive, 16);
    if (len == 0) wcscpy_s(sysDrive, L"C:");
    return std::wstring(sysDrive);
}

static std::wstring MakeHexId(DWORD bytes) {
    wchar_t buf[16];
    BCryptGenRandom(nullptr, (BYTE*)&bytes, 4, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    swprintf_s(buf, L"%08X", bytes);
    return buf;
}

static bool GuidEq(const GUID& a, const GUID& b) {
    return memcmp(&a, &b, sizeof(GUID)) == 0;
}

bool SpoofVolumeSerialNumbers(bool dryRun) {
    wchar_t volName[MAX_PATH];
    HANDLE hFind = FindFirstVolumeW(volName, MAX_PATH);
    if (hFind == INVALID_HANDLE_VALUE) return false;

    bool anyOk = false;

    do {
        wchar_t paths[MAX_PATH];
        DWORD len = 0;
        if (!GetVolumePathNamesForVolumeNameW(volName, paths, MAX_PATH, &len)) continue;
        if (len == 0 || paths[0] == 0) continue;
        // Need a drive-letter mount point ("C:\") to form the "\\.\C:" device path.
        if (paths[1] != L':') continue;

        DWORD newSerial = 0;
        BCryptGenRandom(NULL, (BYTE*)&newSerial, 4, BCRYPT_USE_SYSTEM_PREFERRED_RNG);

        if (dryRun) {
            anyOk = true;
            wprintf(L"  [DRY] Volume %s serial -> %08X\n", paths, newSerial);
            continue;
        }

        // Write via raw disk handle to NTFS boot sector offset 0x48.
        // Device path must be "\\.\C:" (drive letter + colon, no trailing slash).
        // Previously this did paths[0] + pop_back(), yielding "\\.\" and failing
        // on every volume, so volume serials were never actually written.
        std::wstring devPath = L"\\\\.\\";
        devPath += paths[0]; // drive letter
        devPath += L':';

        HANDLE hVol = CreateFileW(devPath.c_str(), GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (hVol == INVALID_HANDLE_VALUE) continue;

        BYTE bootSector[512];
        DWORD bytesRead;
        SetFilePointer(hVol, 0, NULL, FILE_BEGIN);
        if (ReadFile(hVol, bootSector, 512, &bytesRead, NULL) && bytesRead == 512) {
            if (memcmp(bootSector + 3, "NTFS", 4) == 0) {
                memcpy(bootSector + 0x48, &newSerial, 4);
                SetFilePointer(hVol, 0, NULL, FILE_BEGIN);
                DWORD written = 0;
                if (WriteFile(hVol, bootSector, 512, &written, NULL) && written == 512) {
                    anyOk = true;
                    wprintf(L"  [OK] Volume %s serial -> %08X\n", paths, newSerial);
                } else {
                    wprintf(L"  [FAIL] Volume %s serial write failed (error=%lu)\n", paths, GetLastError());
                }
            }
        }
        CloseHandle(hVol);

    } while (FindNextVolumeW(hFind, volName, MAX_PATH));
    FindVolumeClose(hFind);
    return anyOk;
}

bool SpoofSystemVolumeGuid(bool dryRun) {
    // DISABLED BY DEFAULT for boot safety.
    //
    // This previously rewrote the SYSTEM/OS partition's GPT unique GUID online,
    // on the live boot disk, via IOCTL_DISK_SET_DRIVE_LAYOUT_EX, with NO backup.
    // The Windows Boot Manager / BCD resolve the OS partition by that GUID, so
    // changing it can render the machine UNBOOTABLE (boot error 0xc000000e) with
    // nothing to restore from (the JSON backup never captured the original GUID).
    //
    // Refuse to touch the system partition. To re-enable this safely a future
    // version must: (1) back up the original PartitionId, (2) require an explicit
    // opt-in flag + confirmation, and (3) repair BCD (bcdboot / bcdedit) so the
    // boot references stay consistent afterwards.
    (void)dryRun;
    wprintf(L"[skip] System partition GUID left unchanged (boot-safety guard; see volume.cpp)\n");
    return false;
}

bool SpoofVolumeGuids(bool dryRun) {
    std::wstring sysVol = GetSystemVolume();
    bool anyOk = false;

    wchar_t volName[MAX_PATH];
    HANDLE hFind = FindFirstVolumeW(volName, MAX_PATH);
    if (hFind == INVALID_HANDLE_VALUE) return false;

    do {
        // System volume is handled offline-safely by SpoofSystemVolumeGuid;
        // never diskpart it online (boot stability risk).
        wchar_t dosName[MAX_PATH];
        DWORD charCount = 0;
        GetVolumePathNamesForVolumeNameW(volName, dosName, MAX_PATH, &charCount);

        if (charCount > 0) {
            std::wstring dosPath(dosName);
            if (!dosPath.empty() && dosPath[0] == sysVol[0]) continue;
        }

        if (dryRun) {
            anyOk = true;
            continue;
        }

        // Patch the GPT partition unique GUID via raw IOCTL on the volume.
        // The previous diskpart step used "uniqueid volume" (not a valid diskpart
        // command -- uniqueid operates on a DISK) with a FindVolume index that
        // does not match diskpart's numbering, so it always failed; the IOCTL
        // below is the real mechanism, so the broken diskpart call was removed.
        std::wstring rawVol(volName);
        while (!rawVol.empty() && rawVol.back() == L'\\') rawVol.pop_back();

        HANDLE hVol = CreateFileW(rawVol.c_str(),
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, OPEN_EXISTING, 0, nullptr);

        if (hVol != INVALID_HANDLE_VALUE) {
            PARTITION_INFORMATION_EX pix = {};
            DWORD bytesRet = 0;
            if (DeviceIoControl(hVol, IOCTL_DISK_GET_PARTITION_INFO_EX,
                nullptr, 0, &pix, sizeof(pix), &bytesRet, nullptr)) {
                if (pix.PartitionStyle == PARTITION_STYLE_GPT) {
                    BCryptGenRandom(nullptr, (BYTE*)&pix.Gpt.PartitionId,
                        sizeof(GUID), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
                    // Set RFC4122 variant/version bits
                    ((BYTE*)&pix.Gpt.PartitionId)[7] = (((BYTE*)&pix.Gpt.PartitionId)[7] & 0x0F) | 0x40;
                    ((BYTE*)&pix.Gpt.PartitionId)[8] = (((BYTE*)&pix.Gpt.PartitionId)[8] & 0x3F) | 0x80;
                    SET_PARTITION_INFORMATION_EX setpix = {};
                    setpix.PartitionStyle = pix.PartitionStyle;
                    setpix.Gpt = pix.Gpt;
                    if (DeviceIoControl(hVol, IOCTL_DISK_SET_PARTITION_INFO_EX,
                        &setpix, sizeof(setpix), nullptr, 0, &bytesRet, nullptr)) {
                        anyOk = true;
                        wprintf(L"  [OK] Volume %s partition GUID randomized\n", rawVol.c_str());
                    } else {
                        wprintf(L"  [FAIL] Volume %s GUID set failed (error=%lu)\n", rawVol.c_str(), GetLastError());
                    }
                }
            }
            CloseHandle(hVol);
        }

    } while (FindNextVolumeW(hFind, volName, MAX_PATH));

    FindVolumeClose(hFind);

    // Handle system volume via physical drive (safe offline approach)
    SpoofSystemVolumeGuid(dryRun);

    return anyOk;
}
