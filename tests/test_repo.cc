#include "search_repo.h"
#include <catch2/catch_test_macros.hpp>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_sinks.h>

TEST_CASE("Initialize database", "[repo]") {
    auto logger = spdlog::stdout_logger_st("repo-test");
    logger->set_level(spdlog::level::trace);
    logger->set_pattern("[%^---%L---%$] %v");
    auto repo = std::make_shared<SearchSQLiteRepository>(logger);
    REQUIRE(repo->Init("test_init.db") == 0);
    REQUIRE(repo->Init("test_init.db") == 0);
    spdlog::shutdown();
}
