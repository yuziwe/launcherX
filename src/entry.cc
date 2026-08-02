#include "search_app.h"
#include <QApplication>
#include <QMessageBox>
#include <spdlog/sinks/daily_file_sink.h>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    auto logger = spdlog::daily_logger_format_mt("launcherX",
                                                 "logs/launcherX.log", 2, 30);
#ifdef _LAUNCHERX_DEBUG
    logger->set_level(spdlog::level::debug);
#endif // _LAUNCHERX_DEBUG
    logger->set_pattern("[%H:%M:%S %z] [%n] [%^---%L---%$] [thread %t] %v");
    spdlog::flush_every(std::chrono::seconds(1));

    SearchApp::getInstance().Init(logger);
    SearchApp::getInstance().RegistHotKey(SearchApp::KeyMod::MD_ALT,
                                          SearchApp::KeyCode::CD_SPACE,
                                          SearchApp::KeyAction::START_SEARCH);
    int ret = app.exec();

    spdlog::shutdown();

    return ret;
}
