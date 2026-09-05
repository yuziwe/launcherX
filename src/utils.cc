#include "utils.h"
#include <spdlog/spdlog.h>
#ifdef _WIN32
#include <Windows.h>
#include <shellapi.h>
#endif // _WIN32
#include <unordered_map>

static std::unordered_map<LauncherXOps, std::string> launcherXOpsMap = {
    {LauncherXOps::OpenOps, "open"},
    {LauncherXOps::RunAsOps, "runas"},
};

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

LauncherXUtilError RunX(LauncherXOps ops, const std::string &exe) {
#ifdef _WIN32
    HINSTANCE result = ShellExecuteW(
        nullptr,
        U8ToU16(std::move(launcherXOpsMap[ops])).data(), // request elevation
        U8ToU16(std::move(exe)).data(),                  // current executable
        nullptr, // command-line arguments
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

LauncherXUtilError RunAsAdministrator() {
#ifdef _WIN32
    wchar_t exePath[MAX_PATH] = {0};

    if (!GetModuleFileNameW(nullptr, exePath, MAX_PATH)) {
        SPDLOG_ERROR("GetModuleFileNameW error: {}", GetLastError());
        return LauncherXUtilError::Unkown;
    }
    return RunX(LauncherXOps::RunAsOps, U16ToU8(exePath));
#else
    return LauncherXUtilError::Unsupport;
#endif // _WIN32
}

std::string U16ToU8(const std::wstring &&str) {
#ifdef _WIN32
    if (str.empty())
        return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, str.c_str(),
                                  static_cast<int>(str.size()), nullptr, 0,
                                  nullptr, nullptr);
    if (!len)
        return "";
    std::string convStr(len, '\0');
    if (!WideCharToMultiByte(CP_UTF8, 0, str.c_str(),
                             static_cast<int>(str.size()), &convStr[0], len,
                             nullptr, nullptr)) {
        return "";
    }
    return convStr;
#else
    return "";
#endif // _WIN32
}

std::wstring U8ToU16(const std::string &&str) {
#ifdef _WIN32
    if (str.empty())
        return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(),
                                  static_cast<int>(str.size()), nullptr, 0);
    if (!len)
        return L"";
    std::wstring convStr(len, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, 0, str.c_str(),
                             static_cast<int>(str.size()), &convStr[0], len)) {
        return L"";
    }
    return convStr;
#else
    return "";
#endif // _WIN32
}

uint64_t GetCatelogFrn(const std::string &dir) {
#ifdef _WIN32
    auto   conv = U8ToU16(std::move(dir));
    HANDLE hd = CreateFileW(conv.data(), FILE_READ_ATTRIBUTES, 0, nullptr,
                            OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (INVALID_HANDLE_VALUE == hd)
        return 0;

    FILE_ID_INFO info{};
    uint64_t     frn;
    if (0 != GetFileInformationByHandleEx(hd, FileIdInfo, &info,
                                          sizeof(FILE_ID_INFO))) {
        frn = *reinterpret_cast<uint64_t *>(&info.FileId);
    }

    CloseHandle(hd);
    return frn;
#else
    return 0;
#endif // _WIN32
}
