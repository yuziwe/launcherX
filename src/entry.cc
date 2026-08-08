#include "search_app.h"
#include <QApplication>
#include <QMessageBox>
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

    auto repo = std::make_shared<SearchSQLiteRepository>(logger);
    rc        = repo->Init(DB_PATH);
    if (rc != 0) {
        logger->error("Init repository failed");
        spdlog::shutdown();
        return rc;
    }

    auto service = std::make_shared<SearchService>(logger, repo);

    SearchApp::getInstance().Init(logger, service);
    SearchApp::getInstance().RegistHotKey(SearchApp::KeyMod::MD_ALT,
                                          SearchApp::KeyCode::CD_SPACE,
                                          SearchApp::KeyAction::START_SEARCH);

    rc = app.exec();

    spdlog::shutdown();

    return rc;
}
