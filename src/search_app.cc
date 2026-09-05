#include "search_app.h"
#include "utils.h"
#include <QApplication>
#include <QGuiApplication>
#include <QLayout>
#include <QLineEdit>
#include <QScreen>
#include <QSizePolicy>
#include <QStandardItemModel>

#ifdef Q_OS_WIN
#include <windows.h>
#endif // Q_OS_WIN

#define LOGGER_NAME "search_bar"

#ifdef Q_OS_WIN
static QMap<SearchApp::KeyMod, UINT> KeyModMap = {
    {SearchApp::KeyMod::MD_ALT, MOD_ALT},
};

static QMap<SearchApp::KeyCode, UINT> KeyCodeMap = {
    {SearchApp::KeyCode::CD_SPACE, VK_SPACE},
};
#endif // Q_OS_WIN

SearchApp &SearchApp::getInstance() {
    static SearchApp ins;
    return ins;
}

SearchApp::SearchApp() : m_width(0), m_height(0), m_x(0), m_y(0) {}

SearchApp::~SearchApp() {
    m_systemTray.hide();
#ifdef Q_OS_WIN
    UnregisterHotKey((HWND)this->winId(), (int)KeyAction::START_SEARCH);
#endif // Q_OS_WIN
}

void SearchApp::Init(std::shared_ptr<spdlog::logger> logger,
                     std::shared_ptr<SearchService> service, int w, int h) {
    m_width         = w;
    m_height        = h;
    m_logger        = logger;
    m_searchService = service;

    this->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
    this->setAttribute(Qt::WA_TranslucentBackground);
    this->setMaximumHeight(m_height);
    this->setFixedPosition();
    this->resetUi();
    this->setSystemTray();

    this->setUi();

    this->setKeyShort();

    connect(m_searchInput.get(), &QLineEdit::textChanged, this,
            &SearchApp::onSearchChanged);

    connect(m_searchResult.get(), &QListView::clicked, this,
            &SearchApp::onSearchResultClicked);
}

void SearchApp::RegistHotKey(KeyMod mod, KeyCode code, KeyAction action) {
#ifdef Q_OS_WIN
    RegisterHotKey((HWND)this->winId(), (int)action, KeyModMap[mod],
                   KeyCodeMap[code]);
#endif // Q_OS_WIN
}

void SearchApp::setUi() {
    m_layout      = std::make_unique<QVBoxLayout>(this);

    m_searchInput = std::make_unique<QLineEdit>(this);
    m_searchInput->setFixedSize(this->frameSize().width(), SEARCHBAR_HEIGHT);

    m_searchModel  = std::make_unique<QStandardItemModel>();

    m_searchResult = std::make_unique<QListView>(this);
    m_searchResult->setModel(m_searchModel.get());
    m_searchResult->setVisible(false);
    m_searchResult->setSizePolicy(QSizePolicy::Expanding,
                                  QSizePolicy::Expanding);
    m_searchResult->setFixedHeight(SEARCHRES_HEIGHT);

    m_layout->addWidget(m_searchInput.get());
    m_layout->addWidget(m_searchResult.get());
    this->setLayout(m_layout.get());
}

void SearchApp::setKeyShort() {
    m_up = std::make_unique<QShortcut>(QKeySequence("Up"), this);
    connect(m_up.get(), &QShortcut::activated, [this]() {
        auto idx = m_searchResult->currentIndex();
        if (idx.row() > 0) {
            if (!m_searchResult->hasFocus())
                m_searchResult->setFocus();
            m_searchResult->setCurrentIndex(
                m_searchModel->index(idx.row() - 1, 0));
        }
    });

    m_down = std::make_unique<QShortcut>(QKeySequence("Down"), this);
    connect(m_down.get(), &QShortcut::activated, [this]() {
        auto idx = m_searchResult->currentIndex();
        if (m_searchModel->rowCount() > 1 &&
            idx.row() < m_searchModel->rowCount() - 1) {
            if (!m_searchResult->hasFocus())
                m_searchResult->setFocus();
            m_searchResult->setCurrentIndex(
                m_searchModel->index(idx.row() + 1, 0));
        }
    });

    m_esc = std::make_unique<QShortcut>(QKeySequence("Esc"), this);
    connect(m_esc.get(), &QShortcut::activated, [this]() {
        if (this->isVisible()) {
            m_searchModel->clear();
            m_searchInput->clear();
            m_searchResult->setVisible(false);
            this->hide();
        }
    });
}

void SearchApp::setFixedPosition() {
    auto screenGeometry = QGuiApplication::primaryScreen()->availableGeometry();
    auto windowGeometry = this->frameGeometry();
    m_x = (screenGeometry.center() - windowGeometry.center()).x();
    m_y = windowGeometry.y() + MARGIN_TOP;
}

void SearchApp::setSystemTray() {
    QAction *exitAction = m_systemTrayMenu.addAction("Exit");
    connect(exitAction, &QAction::triggered, &QApplication::exit);

    m_systemTray.setIcon(QIcon(":/assets/tray.png"));
    m_systemTray.setContextMenu(&m_systemTrayMenu);
    m_systemTray.setVisible(true);
    m_systemTray.show();
}

void SearchApp::autoFocus() {
    this->setWindowState(Qt::WindowActive);
    this->raise();
    this->activateWindow();
    this->m_searchInput->setFocus();
}

bool SearchApp::nativeEvent(const QByteArray &eventType, void *message,
                            qintptr *result) {
#ifdef Q_OS_WIN
    if (eventType == "windows_generic_MSG") {
        MSG *msg = static_cast<MSG *>(message);
        if (msg->message == WM_HOTKEY) {
            KeyAction action = static_cast<KeyAction>(msg->wParam);
            switch (action) {
            case KeyAction::START_SEARCH:
                this->show();
                autoFocus();
                break;
            default:
                break;
            }
        }

        // Hide window when focus changed
        //
        // wParam
        // Indicates when a title bar or icon needs to be changed to indicate an
        // active or inactive state. If an active title bar or icon is to be
        // drawn, the wParam parameter is TRUE. If an inactive title bar or icon
        // is to be drawn, wParam is FALSE.
        if (msg->message == WM_NCACTIVATE) {
            if ((bool)msg->wParam == true) {
                // Resize window when activated window changed
                this->resetUi();
            }

            if ((bool)msg->wParam == false) {
                if (this->isVisible()) {
                    m_searchModel->clear();
                    m_searchInput->clear();
                    m_searchResult->setVisible(false);
                    this->hide();
                    return true;
                }
            }
        }
    }
#endif // Q_OS_WIN
    return false;
}

void SearchApp::resetUi() {
    this->resize(SEARCHBAR_WIDTH, SEARCHBAR_HEIGHT);
    this->move(m_x, m_y);
}

void SearchApp::onSearchChanged(const QString &text) {
    m_searchModel->clear();

    if (text.isNull() || text.isEmpty())
        return;

    // Fuzzy match
    auto results = m_searchService->PrefixMatch(text);
    if (results.empty()) {
        return;
    }

    for (const auto &res : results) {
        auto item = new QStandardItem(res.icon, res.content);
        item->setData(res.path);
        m_searchModel->insertRow(0, item);
    }

    if (!m_searchResult->isVisible()) {
        m_searchResult->setVisible(true);
    }

    m_searchResult->setCurrentIndex(m_searchModel->index(0, 0));
}

void SearchApp::onSearchResultClicked(const QModelIndex &index) {
    auto item = m_searchModel->itemFromIndex(index);
    if (item) {
        auto exePath = item->data().toString().toUtf8().data();
        if (LauncherXUtilError::Ok != RunX(LauncherXOps::OpenOps, exePath)) {
            m_logger->error("Unable to execute: {}", exePath);
        }
    }
}
