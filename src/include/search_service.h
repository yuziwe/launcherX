#pragma once
#include "search_repo.h"
#include <QIcon>
#include <QString>
#include <thread>
#include <unordered_map>
#include <vector>
#ifdef _WIN32
#include <Windows.h>
#include <winioctl.h>
#endif // _WIN32

typedef struct {
    QIcon   icon;
    QString content;
    QString path;
} SearchResult;

class SearchService {
  public:
    SearchService(std::shared_ptr<spdlog::logger>,
                  std::shared_ptr<SearchSQLiteRepository> repo);
    virtual ~SearchService();

  public:
    int                       Init();

    std::vector<SearchResult> PrefixMatch(const QString &keyword);

  private:
    typedef struct {
        int64_t  nxtUsn;
        int64_t  usnJournalID;
        uint16_t minMajorVersion;
        uint16_t maxMajorVersion;
    } USNJournalData;

    typedef struct {
        int64_t     usn;
        uint64_t    reason;
        uint64_t    frn;
        uint64_t    pfrn;
        uint64_t    fileAttr;
        std::string fileName;
    } USNRecord;

    typedef struct {
        intptr_t     hDevice;
        uint8_t     *buffer;
        LPOVERLAPPED overlap;
        std::string  pp;
    } FNIContext;

    // Invoked when the app first startup
    int boot(std::string_view);

    // Sync applications range from last next USN to current next USN
    void syncUSN(int64_t lastUSN);

    // Update latest USN to database
    int updateUSN(int64_t nxtUSN);

    // Get current USN journal
    int  getJournalData();

    bool cacheFileIcon(const QString &filePath, const QString &cachePath,
                       int iconSize = 64);

    bool buildFullPath(const std::unordered_map<uint64_t, USNRecord> &recordMap,
                       const USNRecord &record, std::string &path);

    int  enumerateUSNSection(std::tuple<int64_t, int64_t> section);

    int
    startMonitorInterestedPaths(const std::vector<std::string> &interestPaths);

    void overlapEventLoop();

    void resetMonitorPath(int index);

    void processNotification(int index);

  private:
    std::shared_ptr<spdlog::logger>           m_logger;
    std::shared_ptr<SearchSQLiteRepository>   m_searchRepo;

    std::unordered_map<uint64_t, std::string> m_interest;

    USNJournalData                            m_journalData;

    std::thread                               m_thread;
    std::atomic_bool                          m_stop;
    std::vector<int64_t *>                    m_evts;
    std::vector<FNIContext>                   m_fni;

    std::string                               m_cacheDir;
};
