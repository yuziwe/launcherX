#pragma once
#include <stdint.h>

enum class LauncherXUtilError {
    Ok = 0,
    NeedElevation,
    Unkown,
    Unsupport,
};

#define UNUSED(x) (void)(x)

uint64_t HashBytes(const void *ptr, uint64_t len);

LauncherXUtilError HasAdminPriviledge();

LauncherXUtilError RunAsAdministrator();
