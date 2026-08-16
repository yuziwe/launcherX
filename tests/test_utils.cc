#include "constant.h"
#include "utils.h"
#include <QDir>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

TEST_CASE("string convert") {
    using Catch::Matchers::Equals;
    std::string  nstr = u8"This is a 测试用字符串";
    std::wstring wstr = U8ToU16(std::move(nstr));
    REQUIRE_FALSE(wstr.empty());
    std::string cstr = U16ToU8(std::move(wstr));
    REQUIRE_FALSE(cstr.empty());
    REQUIRE(cstr.size() == nstr.size());
    REQUIRE_THAT(cstr, Equals(nstr));
}

TEST_CASE("File reference number") {
    QDir userDesktopPath(QDir::homePath().append(DESKTOP_APP_USER_SCOPE_PATH));
    QDir userStartMenuPath(QDir::homePath().append(START_MENU_USER_SCOPE_PATH));
    QDir systemDesktopPath(DESKTOP_APP_SYSTEM_SCOPE_PATH);
    QDir systemStartMenuPath(START_MENU_SYSTEM_SCOPE_PATH);
    REQUIRE_FALSE(0 == GetCatelogFrn(std::string(
                           userDesktopPath.absolutePath().toUtf8().data())));
    REQUIRE_FALSE(0 == GetCatelogFrn(std::string(
                           userStartMenuPath.absolutePath().toUtf8().data())));
    REQUIRE_FALSE(0 == GetCatelogFrn(std::string(
                           systemDesktopPath.absolutePath().toUtf8().data())));
    REQUIRE_FALSE(0 ==
                  GetCatelogFrn(std::string(
                      systemStartMenuPath.absolutePath().toUtf8().data())));
}
