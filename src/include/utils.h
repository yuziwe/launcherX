#pragma once
#include <stdint.h>
#include <string>

#define UNUSED(x) (void)(x)

enum class LauncherXUtilError {
    Ok = 0,
    NeedElevation,
    Unkown,
    Unsupport,
};

enum class LauncherXOps {
    OpenOps = 0,
    RunAsOps,
    MaxOps,
};

uint64_t           HashBytes(const void *ptr, uint64_t len);

LauncherXUtilError HasAdminPriviledge();

LauncherXUtilError RunX(LauncherXOps ops, const std::string &exe);

LauncherXUtilError RunAsAdministrator();

std::string        U16ToU8(const std::wstring &&str);

std::wstring       U8ToU16(const std::string &&str);

uint64_t           GetCatelogFrn(const std::string &dir);
