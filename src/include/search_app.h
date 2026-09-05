#pragma once
#include "constant.h"
#include "search_service.h"
#include <QKeyEvent>
#include <QLayout>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QObject>
#include <QShortcut>
#include <QStandardItemModel>
#include <QSystemTrayIcon>
#include <QWidget>
#include <spdlog/spdlog.h>

class SearchApp : public QWidget {
    Q_OBJECT

  public:
    enum class KeyMod {
        MD_ALT,
        MD_CONTROL,
        MD_NOREPEAT,
        MD_SHIFT,
        MD_WIN,
    };

    enum class KeyCode {
        CD_SPACE,
    };

    enum class KeyAction {
        START_SEARCH,
    };

  public:
    virtual ~SearchApp();

    static SearchApp &getInstance();

    void Init(std::shared_ptr<spdlog::logger>, std::shared_ptr<SearchService>,
              int w = WINDOW_MAX_WIDTH, int h = WINDOW_MAX_HEIGHT);

    void RegistHotKey(KeyMod mod, KeyCode code, KeyAction action);

  private:
    void setUi();

    void setKeyShort();

    void setFixedPosition();

    void setSystemTray();

    void autoFocus();

    bool nativeEvent(const QByteArray &eventType, void *message,
                     qintptr *result) override;

    void resetUi();

  public slots:
    void onSearchChanged(const QString &text);

    void onSearchResultClicked(const QModelIndex &index);

  private:
    SearchApp();
    SearchApp(const SearchApp &)  = delete;
    SearchApp(const SearchApp &&) = delete;

  private:
    int                                 m_width;
    int                                 m_height;
    int                                 m_x;
    int                                 m_y;
    QMenu                               m_systemTrayMenu;
    QSystemTrayIcon                     m_systemTray;

    std::shared_ptr<spdlog::logger>     m_logger;
    std::shared_ptr<SearchService>      m_searchService;

    std::unique_ptr<QStandardItemModel> m_searchModel;

    std::unique_ptr<QLayout>            m_layout;
    std::unique_ptr<QLineEdit>          m_searchInput;
    std::unique_ptr<QListView>          m_searchResult;

    std::unique_ptr<QShortcut>          m_up;
    std::unique_ptr<QShortcut>          m_down;
    std::unique_ptr<QShortcut>          m_esc;
};
