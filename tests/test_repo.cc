#include "search_repo.h"
#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>
#include <spdlog/sinks/stdout_sinks.h>
#include <spdlog/spdlog.h>

using Catch::Matchers::Equals;

#define SQLITE_USN_DEFAULT 1

const auto TEST_DB_FILE_PATH = "repo_test.db";
auto       logger            = spdlog::stdout_logger_st("repo-test-main");
auto       repo              = std::make_unique<SearchSQLiteRepository>(logger);

TEST_CASE("Repository lifecycle test") {
    REQUIRE(repo->Init(TEST_DB_FILE_PATH) == 0);
    REQUIRE(repo->Init(TEST_DB_FILE_PATH) == 0);

    SECTION("GetLastUSN") { REQUIRE(repo->GetLastUSN() == SQLITE_USN_DEFAULT); }

    SECTION("InsertOne") {
        SearchData record;
        snprintf(record.name, sizeof(record.name), "Telegram");
        snprintf(
            record.path, sizeof(record.path),
            "C:\\Users\\xxx\\AppData\\Roaming\\Telegram Desktop\\Telegram.exe");
        snprintf(
            record.icon, sizeof(record.icon),
            "4624d4f1c8ab4ee8fb9804fee98594df7f3e9d38ec3cb18cc8502ca64966a716");

        REQUIRE(repo->InsertOne(record) == 0);
    }

    SECTION("BatchInsert") {
        std::vector<SearchData> records(100);

        for (int i = 0; i < 100; ++i) {
            SearchData record;
            snprintf(record.name, sizeof(record.name), "%s%d", "Google", i);
            snprintf(record.path, sizeof(record.path),
                     "C:\\Users\\xxx\\AppData\\Roaming\\Telegram "
                     "Desktop\\Chrome.exe");
            snprintf(record.icon, sizeof(record.icon),
                     "4624d4f1c8ab4ee8fb9804fee98594df7f3e9d38ec3cb18cc8502ca64"
                     "966a716");

            records.push_back(record);
        }

        REQUIRE(repo->BatchInsert(records) == 0);
    }

    SECTION("UpdateByName") {
        SearchData record;
        snprintf(record.name, sizeof(record.name), "VSCode");
        snprintf(
            record.path, sizeof(record.path),
            "C:\\Users\\xxx\\AppData\\Roaming\\Telegram Desktop\\VSCode.exe");
        snprintf(
            record.icon, sizeof(record.icon),
            "4624d4f1c8ab4ee8fb9804fee98594df7f3e9d38ec3cb18cc8502ca64966a716");

        REQUIRE(repo->UpdateByName("Telegram", record) == 0);
    }

    SECTION("DeleteByName") { REQUIRE(repo->DeleteByName("VSCode") == 0); }

    SECTION("GetOne") {
        SearchData record;
        REQUIRE(repo->GetOne("Google1", record) == 0);
        REQUIRE_THAT(record.name, Equals("Google1"));
        REQUIRE_THAT(record.path,
                     Equals("C:\\Users\\xxx\\AppData\\Roaming\\Telegram "
                            "Desktop\\Chrome.exe"));
        REQUIRE_THAT(record.icon, Equals("4624d4f1c8ab4ee8fb9804fee98594df7f3e9"
                                         "d38ec3cb18cc8502ca64966a716"));
    }

    SECTION("PrefixMatch") {
        std::vector<SearchData> records;
        REQUIRE(repo->PrefixMatch("Goo", records) == 0);
        REQUIRE(records.size() == 100);
    }

    SECTION("BatchDeleteByName") {
        char                     buffer[1024] = {0};
        std::vector<std::string> names;
        for (int i = 0; i < 50; ++i) {
            memset(buffer, 0, sizeof(buffer));
            snprintf(buffer, sizeof(buffer), "%s%d", "Google", i);
            names.push_back(buffer);
        }
        REQUIRE(repo->BatchDeleteByName(names) == 0);

        std::vector<SearchData> records;
        REQUIRE(repo->PrefixMatch("Goo", records) == 0);
        REQUIRE(records.size() == 50);
    }

    SECTION("Escape InsertOne") {
        SearchData record;
        snprintf(record.name, sizeof(record.name), "%s", "Sid's CIV");
        snprintf(record.path, sizeof(record.path),
                 "C:\\Users\\xxx\\AppData\\Roaming\\Telegram's "
                 "Desktop\\X's.exe");
        snprintf(record.icon, sizeof(record.icon),
                 "4624d4f1c8ab4ee8fb9804fee98594df7f3e9d38ec3cb18cc8502ca64"
                 "966a716");
        REQUIRE(repo->InsertOne(record) == 0);
    }

    SECTION("Escape BatchInsert") {
        std::vector<SearchData> records(100);

        for (int i = 0; i < 100; ++i) {
            SearchData record;
            snprintf(record.name, sizeof(record.name), "%s%d", "Twitter's", i);
            snprintf(record.path, sizeof(record.path),
                     "C:\\Users\\xxx\\AppData\\Roaming\\Telegram "
                     "Desktop\\Chrome's.exe");
            snprintf(record.icon, sizeof(record.icon),
                     "4624d4f1c8ab4ee8fb9804fee98594df7f3e9d38ec3cb18cc8502ca64"
                     "966a716");

            records.push_back(record);
        }

        REQUIRE(repo->BatchInsert(records) == 0);
    }

    SECTION("Escape UpdateByName") {
        SearchData record;
        snprintf(record.name, sizeof(record.name), "Telegram's");
        snprintf(
            record.path, sizeof(record.path),
            "C:\\Users\\xxx\\AppData\\Roaming\\Telegram Desktop\\VSCode's.exe");
        snprintf(
            record.icon, sizeof(record.icon),
            "4624d4f1c8ab4ee8fb9804fee98594df7f3e9d38ec3cb18cc8502ca64966a716");

        REQUIRE(repo->UpdateByName("Sid's CIV", record) == 0);
    }

    SECTION("Escape DeleteByName") {
        REQUIRE(repo->DeleteByName("Telegram's") == 0);
    }

    SECTION("Escape GetOne") {
        SearchData record;
        REQUIRE(repo->GetOne("Twitter's1", record) == 0);
        REQUIRE_THAT(record.name, Equals("Twitter's1"));
        REQUIRE_THAT(record.path,
                     Equals("C:\\Users\\xxx\\AppData\\Roaming\\Telegram "
                            "Desktop\\Chrome's.exe"));
        REQUIRE_THAT(record.icon, Equals("4624d4f1c8ab4ee8fb9804fee98594df7f3e9"
                                         "d38ec3cb18cc8502ca64966a716"));
    }

    SECTION("Escape PrefixMatch") {
        std::vector<SearchData> records;
        REQUIRE(repo->PrefixMatch("Twi", records) == 0);
        REQUIRE_THAT(records[0].name, Equals("Twitter's0"));
        REQUIRE(records.size() == 100);
    }

    SECTION("Escape BatchDeleteByName") {
        char                     buffer[1024] = {0};
        std::vector<std::string> names;
        for (int i = 0; i < 50; ++i) {
            memset(buffer, 0, sizeof(buffer));
            snprintf(buffer, sizeof(buffer), "%s%d", "Twitter's", i);
            names.push_back(buffer);
        }
        REQUIRE(repo->BatchDeleteByName(names) == 0);

        std::vector<SearchData> records;
        REQUIRE(repo->PrefixMatch("Twitter", records) == 0);
        REQUIRE(records.size() == 50);
    }
}

class repoTestRunListener : public Catch::EventListenerBase {
  public:
    using Catch::EventListenerBase::EventListenerBase;

    void testRunStarting(Catch::TestRunInfo const &) override {
        logger->set_level(spdlog::level::trace);
        logger->set_pattern("[%^---%L---%$] %v");
    }

    void testRunEnded(Catch::TestRunStats const &) override {
        char errMsg[1024] = {0};
        // Clear database created
        if (0 != std::remove(TEST_DB_FILE_PATH)) {
            strerror_s(errMsg, errno);
            logger->error("Unable to remove database: {}", errMsg);
        }

        spdlog::shutdown();
    }

    void testCaseEnded(Catch::TestCaseStats const &) override {
        repo->DeInit();
    }
};

CATCH_REGISTER_LISTENER(repoTestRunListener)
