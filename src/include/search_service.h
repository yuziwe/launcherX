#pragma once
#include "search_repo.h"
#include "timer.h"
#include <QIcon>
#include <QString>
#include <vector>

typedef struct _SearcResult {
    QIcon   icon;
    QString content;
    QString path;
} SearcResult;

class SearchService {
  public:
    SearchService(std::shared_ptr<spdlog::logger>,
                  std::shared_ptr<SearchSQLiteRepository> repo);
    virtual ~SearchService();

  public:
    int                      Init();

    std::vector<SearcResult> PrefixMatch(const QString &keyword);

  private:
    typedef struct {
        int64_t      usn;
        int64_t      reason;
        int64_t      frn;
        int64_t      pfrn;
        int64_t      fileAttr;
        std::wstring fileName;
    } USNRecord;

    // Invoked when the app first startup
    int boot(std::string_view);

    // Sync applications range from last next USN to current next USN
    int syncUSN(void *arg);

    // Update latest USN to database
    int updateUSN();

    // Get next USN of current USN journal
    int64_t getNextUSN();

    bool    cacheFileIcon(const QString &filePath, const QString &cachePath,
                          int iconSize = 64);

    int     enumerateUSNSection(std::tuple<int64_t, int64_t> section);

  private:
    std::shared_ptr<spdlog::logger>         m_logger;
    std::shared_ptr<SearchSQLiteRepository> m_searchRepo;
    LauncherXTimer                          m_timer;

    int64_t                                 m_nxtUSN;
};
