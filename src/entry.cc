#include "search_app.h"
#include "utils.h"
#include <QApplication>
#include <QDir>
#include <filesystem>
#include <spdlog/sinks/daily_file_sink.h>


int main(int argc, char *argv[]) {
    int          rc;
    QApplication app(argc, argv);

    auto logger = spdlog::daily_logger_format_mt("launcherX",
                                                 "logs/launcherX.log", 2, 30);
#ifdef _LAUNCHERX_DEBUG
    logger->set_level(spdlog::level::debug);
#endif // _LAUNCHERX_DEBUG
    logger->set_pattern("[%H:%M:%S %z] [%n] [%^---%L---%$] [thread %t] %v");
    spdlog::flush_every(std::chrono::seconds(1));

    // Check administrator permission
    auto checkResult = HasAdminPriviledge();
    if (LauncherXUtilError::Unkown == checkResult) {
        logger->error("Encountered unkown error when check priviledge");
        spdlog::shutdown();
        return 1;
    } else if (LauncherXUtilError::NeedElevation == checkResult) {
        // Elevate priviledge
        if (LauncherXUtilError::Unkown == RunAsAdministrator()) {
            logger->error("Encountered unkown error when elevate priviledge");
            spdlog::shutdown();
            return 1;
        }
        return 0;
    } else {
        logger->info("You have already owned the administrator priviledge");
    }

    // Create required path based on the application path
    QDir dbDir(std::filesystem::current_path().append(DB_PATH));
    if (!dbDir.exists()) {
        if (!dbDir.mkdir(".")) {
            logger->error("Failed to create database dir");
            spdlog::shutdown();
            return 1;
        }
    }

    // Database
    auto repo = std::make_shared<SearchSQLiteRepository>(logger);
    rc        = repo->Init(DB_FILE_PATH);
    if (rc != 0) {
        logger->error("Init repository failed");
        spdlog::shutdown();
        return rc;
    }

    // Service
    auto service = std::make_shared<SearchService>(logger, repo);
    rc           = service->Init();
    if (rc != 0) {
        logger->error("Init service failed");
        spdlog::shutdown();
        return rc;
    }

    SearchApp::getInstance().Init(logger, service);
    SearchApp::getInstance().RegistHotKey(SearchApp::KeyMod::MD_ALT,
                                          SearchApp::KeyCode::CD_SPACE,
                                          SearchApp::KeyAction::START_SEARCH);

    rc = app.exec();

    spdlog::shutdown();

    return rc;
}
