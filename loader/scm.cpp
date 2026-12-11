#include "scm.h"
#include <windows.h>
#include <stdio.h>

#define DRIVER_NAME L"HwidSpoofer"
#define DRIVER_DISP L"HWID Spoofer Driver"

bool LoadDriver(const std::wstring& driverPath) {
    // SCM stores the ImagePath and resolves a relative path against
    // %SystemRoot%\System32, not the caller's CWD, so StartService would fail
    // to find a driver given as e.g. "driver\hwid.sys". Normalize to a full path.
    wchar_t fullPath[MAX_PATH];
    DWORD n = GetFullPathNameW(driverPath.c_str(), MAX_PATH, fullPath, nullptr);
    if (n == 0 || n >= MAX_PATH) {
        printf("[scm] could not resolve driver path (error=%lu)\n", GetLastError());
        return false;
    }
    if (GetFileAttributesW(fullPath) == INVALID_FILE_ATTRIBUTES) {
        printf("[scm] driver file not found: %ls\n", fullPath);
        return false;
    }

    SC_HANDLE hScm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!hScm) {
        printf("[scm] OpenSCManager failed: %lu\n", GetLastError());
        return false;
    }

    SC_HANDLE hSvc = CreateServiceW(hScm, DRIVER_NAME, DRIVER_DISP,
        SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER, SERVICE_DEMAND_START,
        SERVICE_ERROR_NORMAL, fullPath, nullptr, nullptr, nullptr, nullptr, nullptr);

    if (!hSvc) {
        if (GetLastError() == ERROR_SERVICE_EXISTS) {
            hSvc = OpenServiceW(hScm, DRIVER_NAME, SERVICE_ALL_ACCESS);
        }
        if (!hSvc) {
            printf("[scm] Create/OpenService failed: %lu\n", GetLastError());
            CloseServiceHandle(hScm);
            return false;
        }
    }

    if (!StartServiceW(hSvc, 0, nullptr)) {
        if (GetLastError() != ERROR_SERVICE_ALREADY_RUNNING) {
            printf("[scm] StartService failed: %lu\n", GetLastError());
            CloseServiceHandle(hSvc);
            CloseServiceHandle(hScm);
            return false;
        }
    }

    printf("[scm] driver loaded successfully\n");
    CloseServiceHandle(hSvc);
    CloseServiceHandle(hScm);
    return true;
}

bool UnloadDriver() {
    SC_HANDLE hScm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!hScm) {
        printf("[scm] OpenSCManager failed: %lu\n", GetLastError());
        return false;
    }

    SC_HANDLE hSvc = OpenServiceW(hScm, DRIVER_NAME, SERVICE_ALL_ACCESS);
    if (!hSvc) {
        printf("[scm] OpenService failed: %lu\n", GetLastError());
        CloseServiceHandle(hScm);
        return false;
    }

    bool ok = true;

    SERVICE_STATUS st;
    if (!ControlService(hSvc, SERVICE_CONTROL_STOP, &st)) {
        DWORD err = GetLastError();
        // Already-stopped is fine; anything else means we could not stop it,
        // so the following delete will likely leave the service registered.
        if (err != ERROR_SERVICE_NOT_ACTIVE) {
            printf("[scm] ControlService(STOP) failed: %lu\n", err);
            ok = false;
        }
    } else {
        printf("[scm] driver stopped\n");
    }

    if (!DeleteService(hSvc)) {
        printf("[scm] DeleteService failed: %lu\n", GetLastError());
        ok = false;
    } else {
        printf("[scm] driver deleted\n");
    }

    CloseServiceHandle(hSvc);
    CloseServiceHandle(hScm);
    return ok;
}

bool IsDriverRunning() {
    SC_HANDLE hScm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!hScm) return false;

    SC_HANDLE hSvc = OpenServiceW(hScm, DRIVER_NAME, SERVICE_QUERY_STATUS);
    if (!hSvc) { CloseServiceHandle(hScm); return false; }

    SERVICE_STATUS st = {};
    bool running = QueryServiceStatus(hSvc, &st) && st.dwCurrentState == SERVICE_RUNNING;

    CloseServiceHandle(hSvc);
    CloseServiceHandle(hScm);
    return running;
}
