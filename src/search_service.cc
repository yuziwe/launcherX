#include "search_service.h"
#include "constant.h"
#include "utils.h"
#include <QDir>
#include <QDirListing>
#include <QFileIconProvider>
#include <QIcon>
#include <QStringList>
#include <filesystem>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#include <Windows.h>
#include <winioctl.h>
#endif // _WIN32

SearchService::SearchService(std::shared_ptr<spdlog::logger>         logger,
                             std::shared_ptr<SearchSQLiteRepository> repo)
    : m_logger(logger), m_searchRepo(repo), m_nxtUSN(0) {}

SearchService::~SearchService() { m_searchRepo->DeInit(); }

int SearchService::Init() {
    int  rc = 0;

    QDir cacheDir(std::filesystem::current_path().append(CACHE_PATH));
    if (!cacheDir.exists()) {
        if (!cacheDir.mkdir(".")) {
            m_logger->error("Failed to create cache dir");
            return -1;
        }
    }

    int64_t lastUSN = m_searchRepo->GetLastUSN();
    if (lastUSN < 0) {
        m_logger->error("Invalid USN: {}", lastUSN);
        return -1;
    }

    if (lastUSN == SQLITE_USN_DEFAULT) {
        // First start or app reset
        if (0 != boot(cacheDir.absolutePath().toUtf8().data())) {
            m_logger->error("Boot error");
            return -1;
        }

        // Update USN
        if (0 != updateUSN()) {
            m_logger->error("Update USN failed");
            return -1;
        }
    }

    // Start sync timer
    using std::placeholders::_1;
    std::function<int(void *)> cb =
        std::bind(&SearchService::syncUSN, this, _1);
    m_timer.AddTask(cb, nullptr, static_cast<int64_t>(SYNC_USN_PERIOD));
    m_timer.Start();

    m_logger->debug("Booted");
    return 0;
}

std::vector<SearcResult> SearchService::PrefixMatch(const QString &keyword) {
    return {};
}

int SearchService::boot(std::string_view cacheDir) {
    using F                      = QDirListing::IteratorFlag;
    const auto             flags = QDirListing::IteratorFlag::FilesOnly |
                                   QDirListing::IteratorFlag::ResolveSymlinks |
                                   QDirListing::IteratorFlag::Recursive;

    std::vector<QFileInfo> appPathList;
    QStringList            appNameList;

    // Enumerates the application directory
    QDir userDesktopPath(QDir::homePath().append(DESKTOP_APP_USER_SCOPE_PATH));
    for (const auto &entry :
         QDirListing(userDesktopPath.absolutePath(), flags)) {
        if (!appNameList.contains(entry.fileName().toUtf8())) {
            appNameList.append(entry.fileName().toUtf8());
            appPathList.push_back(entry.fileInfo());
        }
    }

    QDir userStartMenuPath(QDir::homePath().append(START_MENU_USER_SCOPE_PATH));
    for (const auto &entry :
         QDirListing(userStartMenuPath.absolutePath(), flags)) {
        if (!appNameList.contains(entry.fileName().toUtf8())) {
            appNameList.append(entry.fileName().toUtf8());
            appPathList.push_back(entry.fileInfo());
        }
    }

    QDir systemDesktopPath(DESKTOP_APP_SYSTEM_SCOPE_PATH);
    for (const auto &entry :
         QDirListing(systemDesktopPath.absolutePath(), flags)) {
        if (!appNameList.contains(entry.fileName().toUtf8())) {
            appNameList.append(entry.fileName().toUtf8());
            appPathList.push_back(entry.fileInfo());
        }
    }

    QDir systemStartMenuPath(START_MENU_SYSTEM_SCOPE_PATH);
    for (const auto &entry :
         QDirListing(systemStartMenuPath.absolutePath(), flags)) {
        if (!appNameList.contains(entry.fileName().toUtf8())) {
            appNameList.append(entry.fileName().toUtf8());
            appPathList.push_back(entry.fileInfo());
        }
    }

    std::vector<SearchData> records;
    char                    cacheIconPath[_MAX_PATH] = {0};
    for (const auto &app : appPathList) {
        m_logger->info("Loaded: {}", app.fileName().toUtf8().data());
        SearchData record;
        snprintf(record.name, sizeof(record.name), "%s",
                 app.baseName().toUtf8().data());
        snprintf(record.path, sizeof(record.path), "%s",
                 app.filePath().toUtf8().data());

        memset(cacheIconPath, 0, sizeof(cacheIconPath));
        snprintf(cacheIconPath, sizeof(cacheIconPath), "%s/%llu.png",
                 cacheDir.data(), HashBytes(record.name, strlen(record.name)));

        if (!cacheFileIcon(app.filePath(), cacheIconPath)) {
            m_logger->warn("Failed to cache application icon: {}",
                           cacheIconPath);
            continue;
        }

        snprintf(record.icon, sizeof(record.icon), "%s", cacheIconPath);

        m_logger->debug("Cached icon: {}", record.icon);

        records.push_back(record);
    }

    int rc = m_searchRepo->BatchInsert(records);
    if (0 != rc) {
        m_logger->error("Batch insert failed");
        return rc;
    }

    return 0;
}

int64_t SearchService::getNextUSN() {
#ifdef _WIN32
    int64_t             nxtUSN = 0;
    HANDLE              device = INVALID_HANDLE_VALUE;
    USN_JOURNAL_DATA_V0 journalData{};
    DWORD               bytesReturned = 0;
    device = CreateFileW(L"\\\\.\\C:", GENERIC_READ,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         OPEN_EXISTING, 0, nullptr);
    if (INVALID_HANDLE_VALUE == device) {
        m_logger->error("Create device handle failed: {}", GetLastError());
        return -1;
    }

    if (!DeviceIoControl(device, FSCTL_QUERY_USN_JOURNAL, nullptr, 0,
                         &journalData, sizeof(journalData), &bytesReturned,
                         nullptr)) {
        m_logger->error("Query USN failed: {}", GetLastError());
        CloseHandle(device);
        return -1;
    }

    nxtUSN = journalData.NextUsn;

    CloseHandle(device);

    m_logger->debug("Next USN: {}", nxtUSN);

    return nxtUSN;
#else
    return -1;
#endif // _WIN32
}

int SearchService::syncUSN(void *arg) {
#ifdef _WIN32
    UNUSED(arg);

    auto nxtUSN = getNextUSN();
    if (nxtUSN > m_nxtUSN) {
        // TODO: Synchronize applications
    }
    return 0;
#else
    return -1;
#endif // _WIN32
}

int SearchService::updateUSN() {
#ifdef _WIN32
    // Get next USN
    auto nxtUSN = getNextUSN();
    if (nxtUSN < 0) {
        m_logger->error("Failed to get next USN");
        return -1;
    }

    if (0 != m_searchRepo->UpdateLastUSN(nxtUSN)) {
        m_logger->error("Failed to update USN");
        return -1;
    }

    m_nxtUSN = nxtUSN;

    return 0;
#else
    return -1;
#endif // _WIN32
}

bool SearchService::cacheFileIcon(const QString &filePath,
                                  const QString &cachePath, int iconSize) {
    QFileInfo info(filePath);

    if (!info.exists()) {
        m_logger->error("Invalid file path: {}", filePath.toUtf8().data());
        return false;
    }

    QFileIconProvider provider;
    QIcon             icon = provider.icon(info);
    if (icon.isNull()) {
        m_logger->error("Extract file icon failed");
        return false;
    }

    QPixmap pixmap = icon.pixmap(iconSize, iconSize);
    if (pixmap.isNull()) {
        m_logger->error("Create pixmap failed");
        return false;
    }

    return pixmap.save(cachePath, "PNG");
}

int SearchService::enumerateUSNSection(std::tuple<int64_t, int64_t> section) {
#ifdef _WIN32
    const auto [lowUsn, highUsn] = section;

    HANDLE device                = INVALID_HANDLE_VALUE;
    device = CreateFileW(L"\\\\.\\C:", GENERIC_READ,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         OPEN_EXISTING, 0, nullptr);
    if (INVALID_HANDLE_VALUE == device) {
        m_logger->error("Create device handle failed: {}", GetLastError());
        return -1;
    }

    MFT_ENUM_DATA mft = {
        .StartFileReferenceNumber = 0, .LowUsn = lowUsn, .HighUsn = highUsn};
    BYTE buffer[USN_RECORD_MAX_NUM * USN_RECORD_SIZE] = {0};
    std::unordered_map<int64_t, USNRecord> validRecords;

    auto roughFilter = [](DWORD reason, DWORD attr) {
        // We focus on `create, delete` for `directory` and `symbolic link`
        return (reason & static_cast<DWORD>(USN_REASON_FILE_CREATE |
                                            USN_REASON_FILE_DELETE)) &&
               (attr & static_cast<DWORD>(FILE_ATTRIBUTE_DIRECTORY |
                                          FILE_ATTRIBUTE_REPARSE_POINT));
    };

    for (;;) {
        DWORD bytesReturned = 0;
        auto  rc =
            DeviceIoControl(device, FSCTL_ENUM_USN_DATA, &mft, sizeof(mft),
                            buffer, sizeof(buffer), &bytesReturned, nullptr);
        if (!rc) {
            if (ERROR_HANDLE_EOF == rc)
                break;

            m_logger->error("FSCTL_ENUM_USN_DATA error: {}", GetLastError());
            break;
        }

        auto  nextSart    = *reinterpret_cast<DWORDLONG *>(buffer);

        BYTE *p           = buffer + sizeof(DWORDLONG);
        DWORD remainBytes = bytesReturned - sizeof(DWORDLONG);

        while (remainBytes > 0) {
            auto *record = reinterpret_cast<USN_RECORD_V2 *>(p);

            if (roughFilter(record->Reason, record->FileAttributes)) {
                USNRecord item;
                item.usn    = static_cast<int64_t>(record->Usn);
                item.reason = static_cast<int64_t>(record->Reason);
                item.frn    = static_cast<int64_t>(record->FileReferenceNumber);
                item.pfrn =
                    static_cast<int64_t>(record->ParentFileReferenceNumber);
                item.fileAttr = static_cast<int64_t>(record->FileAttributes);
                item.fileName = std::wstring(
                    reinterpret_cast<WCHAR *>(reinterpret_cast<BYTE *>(record) +
                                              record->FileNameOffset),
                    record->FileNameLength / sizeof(WCHAR));

                // Update with latestest item
                validRecords[item.frn] = item;
            }

            p += record->RecordLength;
            remainBytes -= record->RecordLength;
        }

        mft.StartFileReferenceNumber = nextSart;
    }

    auto newSymlinkFilter = [](int64_t reason, int64_t attr) {
        return (!(attr & static_cast<int64_t>(FILE_ATTRIBUTE_DIRECTORY))) &&
               (reason & static_cast<int64_t>(USN_REASON_FILE_CREATE));
    };

    auto delSymlinkFilter = [](int64_t reason, int64_t attr) {
        return (!(attr & static_cast<int64_t>(FILE_ATTRIBUTE_DIRECTORY))) &&
               (reason & static_cast<int64_t>(USN_REASON_FILE_DELETE));
    };

    std::vector<SearchData>   newRecords;
    std::vector<std::wstring> delRecords;
    for (const auto [_, record] : validRecords) {
        if (newSymlinkFilter(record.reason, record.fileAttr)) {
            // TODO: Build full path
        } else if (delSymlinkFilter(record.reason, record.fileAttr)) {
            // TODO: Record name to delete later
            delRecords.push_back(record.fileName);
        }
    }

    int irc = m_searchRepo->BatchInsert(newRecords);
    if (0 != irc) {
        m_logger->error("BatchInsert failed");
    }

    int drc = m_searchRepo->BatchDeleteByName(delRecords);
    if (0 != drc) {
        m_logger->error("BatchDelete failed");
    }

    return irc == 0 && drc == 0;
#else
    return -1;
#endif // _WIN32
}