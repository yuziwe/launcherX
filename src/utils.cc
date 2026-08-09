#include "utils.h"
#include <spdlog/spdlog.h>
#ifdef _WIN32
#include <Windows.h>
#include <shellapi.h>
#endif // _WIN32

// From [https://github.com/antirez/ds4/ds4.c:1124]
uint64_t HashBytes(const void *ptr, uint64_t len) {
    const uint8_t *p = static_cast<const uint8_t *>(ptr);
    uint64_t       h = 1469598103934665603ull;
    for (uint64_t i = 0; i < len; i++) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

LauncherXUtilError HasAdminPriviledge() {
#ifdef _WIN32
    HANDLE device = INVALID_HANDLE_VALUE;
    device        = CreateFileW(L"\\\\.\\C:", GENERIC_READ,
                                FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (INVALID_HANDLE_VALUE == device) {
        if (GetLastError() == ERROR_ACCESS_DENIED)
            return LauncherXUtilError::NeedElevation;
        SPDLOG_ERROR("Failed to create device: {}", GetLastError());
        return LauncherXUtilError::Unkown;
    }

    CloseHandle(device);

    return LauncherXUtilError::Ok;
#else
    return LauncherXUtilError::Unsupport;
#endif // _WIN32
}

LauncherXUtilError RunAsAdministrator() {
#ifdef _WIN32
    wchar_t exePath[MAX_PATH] = {0};

    if (!GetModuleFileNameW(nullptr, exePath, MAX_PATH)) {
        SPDLOG_ERROR("GetModuleFileNameW error: {}", GetLastError());
        return LauncherXUtilError::Unkown;
    }
    HINSTANCE result = ShellExecuteW(nullptr,
                                     L"runas", // request elevation
                                     exePath,  // current executable
                                     nullptr,  // command-line arguments
                                     nullptr, SW_SHOWNORMAL);

    if (reinterpret_cast<INT_PTR>(result) <= 32) {
        SPDLOG_ERROR("ShellExecuteW error: {}", GetLastError());
        return LauncherXUtilError::Unkown;
    }

    return LauncherXUtilError::Ok;
#else
    return LauncherXUtilError::Unsupport;
#endif // _WIN32
}
