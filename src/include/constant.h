#pragma once
const auto WINDOW_MAX_WIDTH  = 600;
const auto WINDOW_MAX_HEIGHT = 600;
const auto SEARCHBAR_WIDTH   = 600;
const auto SEARCHBAR_HEIGHT  = 60;
const auto MARGIN_TOP        = 400;
const auto SEARCHRES_HEIGHT  = 300;

const auto LOG_OUTPUT        = "logs/";
const auto CACHE_PATH        = "cache/";
const auto DB_PATH           = "db/";
const auto DB_FILE_PATH      = "db/launcherX.db";

const auto START_MENU_SYSTEM_SCOPE_PATH =
    "C:/ProgramData/Microsoft/Windows/Start Menu/Programs";
const auto START_MENU_USER_SCOPE_PATH =
    "/AppData/Roaming/Microsoft/Windows/Start Menu/Programs";
const auto DESKTOP_APP_SYSTEM_SCOPE_PATH = "C:/Users/Public/Desktop";
const auto DESKTOP_APP_USER_SCOPE_PATH   = "/Desktop";

const auto SQLITE_USN_DEFAULT            = 1;

#define SQLITE_STATEMENT_LEN   1024
#define SQLITE_META_MINVER     1
#define SQLITE_META_TABLE      "meta"
#define SQLITE_APP_TABLE       "launcher_x"
#define SQLITE_EXPECT_MAX_NUMS 256
#define ARRAY_SIZE(x)          (sizeof(x) / sizeof(x[0]))

const auto SYNC_USN_PERIOD    = 5 * 1000;
const auto USN_RECORD_SIZE    = 1024;
const auto USN_RECORD_MAX_NUM = 64;
const auto FNI_SIZE           = 1024;
const auto FNI_MAX_NUM        = 64;
const auto EVT_TIMEOUT        = 200;

const auto CACHE_ICON_FORMAT  = "PNG";