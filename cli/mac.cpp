#include "mac.h"
#include <windows.h>
#include <setupapi.h>
#include <bcrypt.h>
#include <devguid.h>
#include <cfgmgr32.h>
#include <stdio.h>
#include <string>
// DN_NO_DISABLE not in all SDK versions
#ifndef DN_NO_DISABLE
#define DN_NO_DISABLE 0x00008000
#endif

#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "cfgmgr32.lib")

static bool GenerateRandomMac(BYTE mac[6]) {
    // FIX [70]: BCryptGenRandom's NTSTATUS was ignored, so on failure the
    // caller used an uninitialized buffer. Check it and bail on failure.
    NTSTATUS st = BCryptGenRandom(nullptr, mac, 6, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!BCRYPT_SUCCESS(st)) return false;
    // Set locally-administered bit (|0x02), clear multicast bit (&0xFE, LSB).
    mac[0] = (mac[0] & 0xFE) | 0x02;
    return true;
}

static bool WriteMacToRegistry(const wchar_t* enumKey, const BYTE mac[6]) {
    wchar_t hexStr[13];
    swprintf_s(hexStr, L"%02X%02X%02X%02X%02X%02X",
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    HKEY hk = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, enumKey, 0, KEY_SET_VALUE, &hk) != ERROR_SUCCESS) {
        // try enumerate numeric subkeys
        wchar_t subkey[256];
        for (int i = 0; i < 20; i++) {
            swprintf_s(subkey, L"%s\\%04d", enumKey, i);
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkey, 0, KEY_SET_VALUE, &hk) == ERROR_SUCCESS)
                break;
        }
        if (hk == NULL) return false;
    }

    bool ok = (RegSetValueExW(hk, L"NetworkAddress", 0, REG_SZ,
        (BYTE*)hexStr, (DWORD)(wcslen(hexStr) + 1) * 2) == ERROR_SUCCESS);
    RegCloseKey(hk);
    return ok;
}

static bool ResetAdapter(const wchar_t* deviceId) {
    // Use SetupDi to disable then enable the device
    HDEVINFO devInfo = SetupDiGetClassDevsW(&GUID_DEVCLASS_NET, NULL, NULL,
        DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (devInfo == INVALID_HANDLE_VALUE) return false;

    SP_DEVINFO_DATA data = {};
    data.cbSize = sizeof(data);

    bool found = false;
    for (DWORD i = 0; SetupDiEnumDeviceInfo(devInfo, i, &data); i++) {
        wchar_t buf[512];
        if (SetupDiGetDeviceInstanceIdW(devInfo, &data, buf, 512, NULL)) {
            if (wcsstr(buf, deviceId) != nullptr) {
                found = true;
                break;
            }
        }
    }

    if (!found) {
        SetupDiDestroyDeviceInfoList(devInfo);
        return false;
    }

    SP_PROPCHANGE_PARAMS pcp = {};
    pcp.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
    pcp.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
    pcp.StateChange = DICS_DISABLE;
    pcp.Scope = DICS_FLAG_GLOBAL;

    SetupDiSetClassInstallParamsW(devInfo, &data, &pcp.ClassInstallHeader, sizeof(pcp));
    SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, devInfo, &data);

    Sleep(500);

    pcp.StateChange = DICS_ENABLE;
    SetupDiSetClassInstallParamsW(devInfo, &data, &pcp.ClassInstallHeader, sizeof(pcp));
    SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, devInfo, &data);

    SetupDiDestroyDeviceInfoList(devInfo);
    return true;
}

static bool SpoofAdapter(HDEVINFO devInfo, SP_DEVINFO_DATA* devData) {
    wchar_t enumBuf[256];
    DWORD enumLen = 256;
    if (!SetupDiGetDeviceRegistryPropertyW(devInfo, devData, SPDRP_ENUMERATOR_NAME,
        nullptr, (BYTE*)enumBuf, enumLen, &enumLen))
        return false;

    // Only spoof physical adapters. FIX [50]: previously the skip check had an
    // empty body, so virtual/VPN adapters (ROOT, SW, {GUID} enumerators) were
    // spoofed too. Physical NICs are enumerated via PCI or USB; skip anything
    // else outright.
    if (_wcsnicmp(enumBuf, L"PCI", 3) != 0 && _wcsnicmp(enumBuf, L"USB", 3) != 0)
        return false;

    wchar_t configFlagsBuf[32];
    DWORD flagsLen = 32;
    DWORD configFlags = 0;
    if (SetupDiGetDeviceRegistryPropertyW(devInfo, devData, SPDRP_CONFIGFLAGS,
        nullptr, (BYTE*)configFlagsBuf, flagsLen, &flagsLen))
        configFlags = *(DWORD*)configFlagsBuf;

    // FIX [50]: actually skip adapters flagged DN_NO_DISABLE (cannot be
    // disabled -- typically non-removable/virtual), instead of doing nothing.
    if (configFlags & DN_NO_DISABLE)
        return false;

    // Get the NIC registry path
    HKEY hk = SetupDiOpenDevRegKey(devInfo, devData, DICS_FLAG_GLOBAL, 0,
        DIREG_DEV, KEY_READ);
    if (hk == INVALID_HANDLE_VALUE) return false;

    // Read Interface Index for later mapping
    DWORD ifaceIdx = 0;
    DWORD ifaceLen = sizeof(ifaceIdx);
    RegQueryValueExW(hk, L"InterfaceIndex", nullptr, nullptr, (BYTE*)&ifaceIdx, &ifaceLen);

    // Build the class key path manually based on the enum
    wchar_t classBuf[256];
    enumLen = 256;
    SetupDiGetDeviceRegistryPropertyW(devInfo, devData, SPDRP_CLASS,
        nullptr, (BYTE*)classBuf, enumLen, &enumLen);

    wchar_t instanceBuf[256];
    DWORD instanceLen = 256;
    SetupDiGetDeviceRegistryPropertyW(devInfo, devData, SPDRP_HARDWAREID,
        nullptr, (BYTE*)instanceBuf, instanceLen, &instanceLen);

    RegCloseKey(hk);

    // FIX [26]: read this device's NetCfgInstanceId (its network GUID) from the
    // driver/software key so we can select the matching class subkey below,
    // mirroring how RestoreMac in backup.cpp locates the subkey.
    wchar_t deviceGuid[256] = {};
    HKEY drvKey = SetupDiOpenDevRegKey(devInfo, devData, DICS_FLAG_GLOBAL, 0,
        DIREG_DRV, KEY_READ);
    if (drvKey != INVALID_HANDLE_VALUE) {
        DWORD guidType = 0;
        DWORD guidLen = sizeof(deviceGuid);
        if (RegQueryValueExW(drvKey, L"NetCfgInstanceId", nullptr, &guidType,
                (BYTE*)deviceGuid, &guidLen) != ERROR_SUCCESS || guidType != REG_SZ)
            deviceGuid[0] = L'\0';
        else
            deviceGuid[255] = L'\0'; // force NUL-termination
        RegCloseKey(drvKey);
    }
    if (deviceGuid[0] == L'\0') return false;

    BYTE mac[6];
    // FIX [70]: bail if the RNG failed rather than using an uninitialized MAC.
    if (!GenerateRandomMac(mac)) return false;

    // Build registry path: System\CurrentControlSet\Class\{4D36E972-E325-11CE-BFC1-08002BE10318}\000x
    // Find the correct adapter index
    HKEY classRoot;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002BE10318}",
        0, KEY_READ, &classRoot) != ERROR_SUCCESS) return false;

    wchar_t adapterPath[512];
    bool found = false;
    for (int i = 0; i < 20; i++) {
        HKEY subKey;
        wchar_t subNum[16];
        swprintf_s(subNum, L"%04d", i);
        if (RegOpenKeyExW(classRoot, subNum, 0, KEY_READ, &subKey) != ERROR_SUCCESS)
            continue;

        // FIX [49]: zero-initialize the buffer, honor the query result/type,
        // and force NUL-termination before using it as a string.
        wchar_t netCfgId[256] = {};
        DWORD netCfgType = 0;
        DWORD netCfgLen = sizeof(netCfgId);
        LSTATUS qs = RegQueryValueExW(subKey, L"NetCfgInstanceId", nullptr, &netCfgType,
            (BYTE*)netCfgId, &netCfgLen);

        RegCloseKey(subKey);

        if (qs != ERROR_SUCCESS || netCfgType != REG_SZ)
            continue;
        netCfgId[255] = L'\0';

        // FIX [26]: select the correct 000x subkey by matching its
        // NetCfgInstanceId to this device's network GUID (mirrors RestoreMac),
        // instead of the old fallback that always hit the first subkey with any
        // non-empty DriverDesc.
        if (_wcsicmp(netCfgId, deviceGuid) == 0) {
            swprintf_s(adapterPath,
                L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002BE10318}\\%04d",
                i);
            found = true;
            break;
        }
    }
    RegCloseKey(classRoot);

    if (!found) return false;

    if (!WriteMacToRegistry(adapterPath, mac)) return false;

    // Get device ID for reset
    wchar_t devId[256];
    DWORD devIdLen = 256;
    SetupDiGetDeviceInstanceIdW(devInfo, devData, devId, devIdLen, &devIdLen);

    ResetAdapter(devId);
    return true;
}

bool SpoofMacAddresses() {
    HDEVINFO devInfo = SetupDiGetClassDevsW(&GUID_DEVCLASS_NET, nullptr, nullptr,
        DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (devInfo == INVALID_HANDLE_VALUE) return false;

    SP_DEVINFO_DATA devData = {};
    devData.cbSize = sizeof(devData);

    bool anySpoofed = false;
    for (DWORD i = 0; SetupDiEnumDeviceInfo(devInfo, i, &devData); i++) {
        if (SpoofAdapter(devInfo, &devData)) {
            anySpoofed = true;
        }
    }

    SetupDiDestroyDeviceInfoList(devInfo);
    return anySpoofed;
}
