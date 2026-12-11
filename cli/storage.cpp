#include "storage.h"
#include <windows.h>
#include <winioctl.h>
#include <setupapi.h>
#include <bcrypt.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <cfgmgr32.h>

#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "ntdll.lib")

// Device interface class GUID for disks (defined locally to avoid INITGUID /
// extra-lib coupling): GUID_DEVINTERFACE_DISK.
static const GUID kDiskInterfaceGuid =
    { 0x53f56307, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } };

// Cryptographically-random 32-bit value; returns true on success. Previously the
// model/firmware generators used srand(GetTickCount64())+rand(), which returns
// the same value for calls within one ~15 ms tick (correlated fake identities).
static bool SecureRandom(void* out, ULONG len) {
    return BCryptGenRandom(nullptr, (PUCHAR)out, len, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}

static void GenerateFakeSerial(wchar_t* buf, size_t bufsize) {
    BYTE rnd[14] = { 0 };
    if (!SecureRandom(rnd, sizeof(rnd))) {
        // Never emit a serial from uninitialized memory: fail loud, keep zeros.
        wprintf(L"  [WARN] RNG failed; using fallback serial\n");
    }
    swprintf_s(buf, bufsize, L"%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X",
        rnd[0], rnd[1], rnd[2], rnd[3], rnd[4], rnd[5], rnd[6], rnd[7],
        rnd[8], rnd[9], rnd[10], rnd[11], rnd[12], rnd[13]);
}

// Read a REG_SZ value from HKLM\<subkey>; returns L"" if absent/not a string.
static std::wstring ReadHklmSz(const std::wstring& subkey, const wchar_t* value) {
    HKEY hk;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkey.c_str(), 0, KEY_READ, &hk) != ERROR_SUCCESS)
        return L"";
    wchar_t buf[1024];
    DWORD len = sizeof(buf), type = 0;
    std::wstring r;
    if (RegQueryValueExW(hk, value, nullptr, &type, (BYTE*)buf, &len) == ERROR_SUCCESS &&
        type == REG_SZ && len >= sizeof(wchar_t)) {
        DWORD chars = len / sizeof(wchar_t);
        if (chars > 1023) chars = 1023;
        buf[chars] = 0; // force NUL-termination
        r = buf;
    }
    RegCloseKey(hk);
    return r;
}

static bool WriteHklmSz(const std::wstring& subkey, const wchar_t* value, const std::wstring& data) {
    HKEY hk;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkey.c_str(), 0, KEY_SET_VALUE, &hk) != ERROR_SUCCESS)
        return false;
    bool ok = RegSetValueExW(hk, value, 0, REG_SZ,
        (BYTE*)data.c_str(), (DWORD)(data.size() + 1) * sizeof(wchar_t)) == ERROR_SUCCESS;
    RegCloseKey(hk);
    return ok;
}

static std::wstring SanitizeKey(std::wstring s) {
    for (auto& c : s) if (c == L'\\' || c == L'/') c = L'_';
    return s;
}

static std::wstring GetDeviceSerial(HANDLE h) {
    STORAGE_PROPERTY_QUERY q = {};
    q.PropertyId = StorageDeviceProperty;
    q.QueryType = PropertyStandardQuery;

    STORAGE_DEVICE_DESCRIPTOR devDesc = {};
    devDesc.Size = sizeof(devDesc);

    BYTE buf[1024];
    DWORD bytesReturned = 0;

    if (!DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q),
        buf, sizeof(buf), &bytesReturned, nullptr))
        return L"";

    STORAGE_DEVICE_DESCRIPTOR* desc = (STORAGE_DEVICE_DESCRIPTOR*)buf;
    if (desc->SerialNumberOffset == 0 || desc->SerialNumberOffset >= bytesReturned)
        return L"";

    const char* sn = (const char*)buf + desc->SerialNumberOffset;
    // Convert ASCII to wide
    std::wstring ws;
    while (*sn) ws += (wchar_t)*sn++;
    return ws;
}

// Map a physical drive number to its Enum registry key.
//
// The old implementation did devicePath.find(hwIds) -- testing whether a
// HardwareID (e.g. "SCSI\DiskSamsung...") is a substring of "\\.\PhysicalDriveN".
// That is never true, so it always returned "" and every storage registry patch
// was silently skipped. Instead, enumerate the disk device interfaces, match the
// one whose IOCTL_STORAGE_GET_DEVICE_NUMBER equals driveNumber, and derive its
// Enum key from the device instance ID (which IS the Enum subpath).
static std::wstring FindEnumKeyForDrive(int driveNumber) {
    HDEVINFO di = SetupDiGetClassDevsW(&kDiskInterfaceGuid, nullptr, nullptr,
        DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (di == INVALID_HANDLE_VALUE) return L"";

    std::wstring result;
    SP_DEVICE_INTERFACE_DATA ifd = {};
    ifd.cbSize = sizeof(ifd);

    for (DWORD idx = 0;
         SetupDiEnumDeviceInterfaces(di, nullptr, &kDiskInterfaceGuid, idx, &ifd);
         idx++) {
        DWORD needed = 0;
        SetupDiGetDeviceInterfaceDetailW(di, &ifd, nullptr, 0, &needed, nullptr);
        if (needed == 0) continue;

        std::vector<BYTE> buf(needed);
        auto detail = (PSP_DEVICE_INTERFACE_DETAIL_DATA_W)buf.data();
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        SP_DEVINFO_DATA devInfo = {};
        devInfo.cbSize = sizeof(devInfo);
        if (!SetupDiGetDeviceInterfaceDetailW(di, &ifd, detail, needed, nullptr, &devInfo))
            continue;

        HANDLE h = CreateFileW(detail->DevicePath, 0,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;

        STORAGE_DEVICE_NUMBER sdn = {};
        DWORD ret = 0;
        BOOL okn = DeviceIoControl(h, IOCTL_STORAGE_GET_DEVICE_NUMBER, nullptr, 0,
            &sdn, sizeof(sdn), &ret, nullptr);
        CloseHandle(h);
        if (!okn || (int)sdn.DeviceNumber != driveNumber) continue;

        wchar_t instId[512];
        if (SetupDiGetDeviceInstanceIdW(di, &devInfo, instId, 512, nullptr))
            result = std::wstring(L"SYSTEM\\CurrentControlSet\\Enum\\") + instId;
        break;
    }

    SetupDiDestroyDeviceInfoList(di);
    return result;
}

static const wchar_t* kFakeModels[] = {
    L"Samsung SSD 870 EVO 1TB",
    L"WD Blue SN570 1TB NVMe",
    L"Seagate Barracuda 2TB",
    L"Crucial MX500 500GB",
    L"Kingston A2000 500GB NVMe",
    L"Toshiba DT01ACA200",
    L"WD Black 2TB Performance",
    L"Samsung 980 PRO 1TB NVMe"
};
static const int kFakeModelCount = 8;

static std::wstring GetFakeModel() {
    DWORD r = 0;
    SecureRandom(&r, sizeof(r));
    return kFakeModels[r % kFakeModelCount];
}

static std::wstring GetFakeFirmware() {
    wchar_t buf[5];
    const wchar_t hex[] = L"0123456789ABCDEF";
    BYTE rnd[4] = { 0 };
    SecureRandom(rnd, sizeof(rnd));
    for (int i = 0; i < 4; i++) buf[i] = hex[rnd[i] & 0x0F];
    buf[4] = 0;
    return buf;
}

std::vector<StorageDevice> EnumerateStorageDevices() {
    std::vector<StorageDevice> devices;

    for (int i = 0; i < 10; i++) {
        wchar_t path[64];
        swprintf_s(path, L"\\\\.\\PhysicalDrive%d", i);

        HANDLE h = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, OPEN_EXISTING, 0, nullptr);
        // Use continue (not break) so a gap in drive numbering -- e.g. a
        // hot-unplugged PhysicalDrive1 between present 0 and 2 -- does not stop
        // enumeration and leave higher-numbered disks unspoofed.
        if (h == INVALID_HANDLE_VALUE) continue;

        std::wstring serial = GetDeviceSerial(h);
        CloseHandle(h);

        StorageDevice dev;
        dev.path = path;
        dev.serial = serial; // may be empty; still record so it can be spoofed
        dev.enumKey = FindEnumKeyForDrive(i);
        devices.push_back(dev);
    }

    return devices;
}

bool SpoofStorageSerials(bool dryRun) {
    auto devices = EnumerateStorageDevices();
    bool allOk = true;

    for (const auto& dev : devices) {
        if (dryRun) {
            wprintf(L"  [DRY] %s serial -> (random)\n", dev.path.c_str());
            continue;
        }

        if (dev.enumKey.empty()) {
            // Could not resolve this drive's Enum key, so there is nothing to
            // patch. Report it as a failure instead of pretending success.
            wprintf(L"  [FAIL] %s: Enum key not found; serial NOT spoofed\n", dev.path.c_str());
            allOk = false;
            continue;
        }

        std::wstring paramsPath = dev.enumKey + L"\\Device Parameters";
        std::wstring backupKey = std::wstring(L"SOFTWARE\\HwidSpoofer\\Backup\\Storage\\") + SanitizeKey(dev.enumKey);

        // Capture ORIGINAL values once (first run), before overwriting, so
        // RestoreStorageSerials can put them back. Do not overwrite an existing
        // backup (that would record already-spoofed values as the "original").
        HKEY existing;
        bool haveBackup = (RegOpenKeyExW(HKEY_LOCAL_MACHINE, backupKey.c_str(), 0, KEY_READ, &existing) == ERROR_SUCCESS);
        if (haveBackup) RegCloseKey(existing);
        if (!haveBackup) {
            HKEY bk;
            if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, backupKey.c_str(), 0, nullptr, 0,
                    KEY_SET_VALUE, nullptr, &bk, nullptr) == ERROR_SUCCESS) {
                auto setSz = [&](const wchar_t* v, const std::wstring& d) {
                    RegSetValueExW(bk, v, 0, REG_SZ, (BYTE*)d.c_str(),
                        (DWORD)(d.size() + 1) * sizeof(wchar_t));
                };
                setSz(L"EnumKey", dev.enumKey);
                setSz(L"OrigFriendlyName", ReadHklmSz(dev.enumKey, L"FriendlyName"));
                setSz(L"OrigModel", ReadHklmSz(dev.enumKey, L"Model"));
                setSz(L"OrigSerialNumber", ReadHklmSz(paramsPath, L"SerialNumber"));
                setSz(L"OrigFirmwareRevision", ReadHklmSz(paramsPath, L"FirmwareRevision"));
                RegCloseKey(bk);
            }
        }

        // Apply spoofed values.
        wchar_t fakeSerial[64];
        GenerateFakeSerial(fakeSerial, 64);
        std::wstring fakeModel = GetFakeModel();
        std::wstring fakeFw = GetFakeFirmware();

        bool ok = true;
        ok &= WriteHklmSz(dev.enumKey, L"FriendlyName", fakeModel);
        ok &= WriteHklmSz(dev.enumKey, L"Model", fakeModel);
        // SerialNumber + FirmwareRevision live under the Device Parameters subkey.
        WriteHklmSz(paramsPath, L"SerialNumber", fakeSerial);
        WriteHklmSz(paramsPath, L"FirmwareRevision", fakeFw);

        if (ok) {
            wprintf(L"  [OK] %s -> %s (serial %s)\n", dev.path.c_str(), fakeModel.c_str(), fakeSerial);
        } else {
            wprintf(L"  [FAIL] %s: registry write failed (run as admin?)\n", dev.path.c_str());
            allOk = false;
        }
    }

    // Flush WMI
    if (!dryRun) {
        system("winmgmt /syncstore");
    }

    return allOk;
}

bool RestoreStorageSerials() {
    HKEY root;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\HwidSpoofer\\Backup\\Storage", 0, KEY_READ, &root) != ERROR_SUCCESS)
        return false;

    bool any = false;
    wchar_t sub[256];
    DWORD subLen = 256;
    for (DWORD i = 0;
         RegEnumKeyExW(root, i, sub, &subLen, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
         i++, subLen = 256) {
        std::wstring backupKey = std::wstring(L"SOFTWARE\\HwidSpoofer\\Backup\\Storage\\") + sub;
        std::wstring enumKey = ReadHklmSz(backupKey, L"EnumKey");
        if (enumKey.empty()) continue;
        std::wstring paramsPath = enumKey + L"\\Device Parameters";

        std::wstring fn = ReadHklmSz(backupKey, L"OrigFriendlyName");
        std::wstring md = ReadHklmSz(backupKey, L"OrigModel");
        std::wstring sn = ReadHklmSz(backupKey, L"OrigSerialNumber");
        std::wstring fw = ReadHklmSz(backupKey, L"OrigFirmwareRevision");

        // Only values that were actually present originally are written back.
        if (!fn.empty()) any |= WriteHklmSz(enumKey, L"FriendlyName", fn);
        if (!md.empty()) any |= WriteHklmSz(enumKey, L"Model", md);
        if (!sn.empty()) any |= WriteHklmSz(paramsPath, L"SerialNumber", sn);
        if (!fw.empty()) any |= WriteHklmSz(paramsPath, L"FirmwareRevision", fw);
    }
    RegCloseKey(root);
    return any;
}
