#pragma once
#include <stdint.h>
#include <string>

enum class LauncherXUtilError {
    Ok = 0,
    NeedElevation,
    Unkown,
    Unsupport,
};

#define UNUSED(x) (void)(x)

uint64_t           HashBytes(const void *ptr, uint64_t len);

LauncherXUtilError HasAdminPriviledge();

LauncherXUtilError RunAsAdministrator();

std::string        U16ToU8(const std::wstring &&str);

std::wstring       U8ToU16(const std::string &&str);

uint64_t           GetCatelogFrn(const std::string &dir);
