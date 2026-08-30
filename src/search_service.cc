#include "search_service.h"
#include "constant.h"
#include "utils.h"
#include <QDir>
#include <QDirListing>
#include <QFileIconProvider>
#include <QIcon>
#include <QStringList>
#include <filesystem>

SearchService::SearchService(std::shared_ptr<spdlog::logger>         logger,
                             std::shared_ptr<SearchSQLiteRepository> repo)
    : m_logger(logger), m_searchRepo(repo), m_journalData(), m_stop(false) {}

SearchService::~SearchService() {
    m_searchRepo->DeInit();

    m_stop = true;
    m_thread.join();

    for (const auto &x : m_evts) {
#ifdef _WIN32
        CloseHandle(reinterpret_cast<HANDLE *>(x));
#endif // _WIN32
    }
    for (const auto &x : m_fni) {
        delete[] x.buffer;
        delete x.overlap;
#ifdef _WIN32
        CloseHandle(reinterpret_cast<HANDLE *>(x.hDevice));
#endif // _WIN32
    }
}

int SearchService::Init() {
    QDir cacheDir(std::filesystem::current_path().append(CACHE_PATH));
    if (!cacheDir.exists()) {
        if (!cacheDir.mkdir(".")) {
            m_logger->error("Failed to create cache dir");
            return -1;
        }
    }

    std::vector<std::string> interestPaths;

    QDir userDesktopPath(QDir::homePath().append(DESKTOP_APP_USER_SCOPE_PATH));
    uint64_t frn = GetCatelogFrn(
        std::string(userDesktopPath.absolutePath().toUtf8().data()));
    if (0 != frn) {
        m_interest[frn] =
            std::move(userDesktopPath.absolutePath().toUtf8().data());
        interestPaths.push_back(userDesktopPath.absolutePath().toUtf8().data());
        m_logger->debug("user desktop frn: {}", frn);
    } else {
        m_logger->error("Failed to get user desktop frn");
        return -1;
    }

    QDir userStartMenuPath(QDir::homePath().append(START_MENU_USER_SCOPE_PATH));
    frn = GetCatelogFrn(
        std::string(userStartMenuPath.absolutePath().toUtf8().data()));
    if (0 != frn) {
        m_interest[frn] =
            std::move(userStartMenuPath.absolutePath().toUtf8().data());
        interestPaths.push_back(
            userStartMenuPath.absolutePath().toUtf8().data());
        m_logger->debug("user start menu frn: {}", frn);
    } else {
        m_logger->error("Failed to get user start menu frn");
        return -1;
    }

    QDir systemDesktopPath(DESKTOP_APP_SYSTEM_SCOPE_PATH);
    frn = GetCatelogFrn(
        std::string(systemDesktopPath.absolutePath().toUtf8().data()));
    if (0 != frn) {
        m_interest[frn] =
            std::move(systemDesktopPath.absolutePath().toUtf8().data());
        interestPaths.push_back(
            systemDesktopPath.absolutePath().toUtf8().data());
        m_logger->debug("system desktop frn: {}", frn);
    } else {
        m_logger->error("Failed to get system desktop frn");
        return -1;
    }

    QDir systemStartMenuPath(START_MENU_SYSTEM_SCOPE_PATH);
    frn = GetCatelogFrn(
        std::string(systemStartMenuPath.absolutePath().toUtf8().data()));
    if (0 != frn) {
        m_interest[frn] =
            std::move(systemStartMenuPath.absolutePath().toUtf8().data());
        interestPaths.push_back(
            systemStartMenuPath.absolutePath().toUtf8().data());
        m_logger->debug("system start menu frn: {}", frn);
    } else {
        m_logger->error("Failed to get system start menu frn");
        return -1;
    }

    if (0 != getJournalData()) {
        m_logger->error("Failed to get USN journal data");
        return -1;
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
        if (0 != updateUSN(m_journalData.nxtUsn)) {
            m_logger->error("Update USN failed");
            return -1;
        }
    } else {
        syncUSN(lastUSN);
    }

// Start monitoring interested path
#ifdef _WIN32
    HANDLE dev = INVALID_HANDLE_VALUE;
    for (const auto &path : interestPaths) {
        dev = CreateFileW(
            U8ToU16(std::string(path)).c_str(), FILE_LIST_DIRECTORY,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
            FILE_ATTRIBUTE_ARCHIVE | FILE_FLAG_BACKUP_SEMANTICS |
                FILE_FLAG_OVERLAPPED,
            nullptr);
        if (INVALID_HANDLE_VALUE == dev) {
            m_logger->error("Failed to open directory: {}", path);
            return -1;
        }

        uint8_t *buffer = new uint8_t[FNI_MAX_NUM * FNI_SIZE]();
        if (nullptr == buffer) {
            m_logger->error("Failed to create buffer");
            CloseHandle(dev);
            return -1;
        }

        auto evt = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        if (nullptr == evt) {
            m_logger->error("Failed to create event: {}", GetLastError());
            delete[] buffer;
            CloseHandle(dev);
            return -1;
        }

        LPOVERLAPPED lpoverlapped = new OVERLAPPED();
        if (nullptr == lpoverlapped) {
            m_logger->error("Failed to create overlapped");
            CloseHandle(evt);
            delete[] buffer;
            CloseHandle(dev);
            return -1;
        }

        lpoverlapped->hEvent     = evt;
        lpoverlapped->Offset     = 0;
        lpoverlapped->OffsetHigh = 0;

        if (!ReadDirectoryChangesExW(dev, buffer, FNI_MAX_NUM * FNI_SIZE, TRUE,
                                     FILE_NOTIFY_CHANGE_FILE_NAME |
                                         FILE_NOTIFY_CHANGE_DIR_NAME |
                                         FILE_NOTIFY_CHANGE_CREATION,
                                     nullptr, lpoverlapped, nullptr,
                                     ReadDirectoryNotifyExtendedInformation)) {
            m_logger->error("Failed to read directory changes: {}",
                            GetLastError());
            CloseHandle(evt);
            delete lpoverlapped;
            delete[] buffer;
            CloseHandle(dev);
            return -1;
        }

        FNIContext ctx = {
            reinterpret_cast<intptr_t>(dev),
            buffer,
            lpoverlapped,
        };

        m_evts.push_back(reinterpret_cast<int64_t *>(evt));
        m_fni.push_back(ctx);
    }
#endif // _WIN32

    m_thread = std::thread([&]() {
        while (!m_stop) {
            auto dwEvent = WaitForMultipleObjects(
                static_cast<DWORD>(m_evts.size()),
                reinterpret_cast<HANDLE *>(m_evts.data()), false, EVT_TIMEOUT);
            switch (dwEvent) {
            case WAIT_OBJECT_0: {
                // userDesktopPath
                DWORD cbRet = 0;
                if (!GetOverlappedResult(
                        reinterpret_cast<HANDLE>(m_fni[0].hDevice),
                        m_fni[0].overlap, &cbRet, FALSE)) {
                    m_logger->error("overlap IO Error: {}", GetLastError());
                    break;
                }

                // Process
                uint8_t                          *p       = m_fni[0].buffer;
                PFILE_NOTIFY_EXTENDED_INFORMATION fNotify = nullptr;
                do {
                    fNotify =
                        reinterpret_cast<PFILE_NOTIFY_EXTENDED_INFORMATION>(p);
                    switch (fNotify->Action) {
                    case FILE_ACTION_ADDED:
                        m_logger->debug(
                            "FILE_ACTION_ADDED: {}",
                            U16ToU8(std::move(std::wstring(
                                reinterpret_cast<WCHAR *>(fNotify->FileName),
                                fNotify->FileNameLength / sizeof(WCHAR)))));
                        break;
                    case FILE_ACTION_REMOVED:
                        m_logger->debug(
                            "FILE_ACTION_REMOVED: {}",
                            U16ToU8(std::move(std::wstring(
                                reinterpret_cast<WCHAR *>(fNotify->FileName),
                                fNotify->FileNameLength / sizeof(WCHAR)))));
                        break;
                    case FILE_ACTION_MODIFIED:
                        m_logger->debug(
                            "FILE_ACTION_MODIFIED: {}",
                            U16ToU8(std::move(std::wstring(
                                reinterpret_cast<WCHAR *>(fNotify->FileName),
                                fNotify->FileNameLength / sizeof(WCHAR)))));
                        break;
                    case FILE_ACTION_RENAMED_OLD_NAME:
                        m_logger->debug(
                            "FILE_ACTION_RENAMED_OLD_NAME: {}",
                            U16ToU8(std::move(std::wstring(
                                reinterpret_cast<WCHAR *>(fNotify->FileName),
                                fNotify->FileNameLength / sizeof(WCHAR)))));
                        break;
                    case FILE_ACTION_RENAMED_NEW_NAME:
                        m_logger->debug(
                            "FILE_ACTION_RENAMED_NEW_NAME: {}",
                            U16ToU8(std::move(std::wstring(
                                reinterpret_cast<WCHAR *>(fNotify->FileName),
                                fNotify->FileNameLength / sizeof(WCHAR)))));
                        break;
                    }

                    p += fNotify->NextEntryOffset;
                } while (fNotify->NextEntryOffset != 0);

                // Register once again
                ResetEvent(reinterpret_cast<HANDLE>(m_evts[0]));
                ZeroMemory(m_fni[0].overlap, sizeof(OVERLAPPED));
                m_fni[0].overlap->Offset     = 0;
                m_fni[0].overlap->OffsetHigh = 0;
                m_fni[0].overlap->hEvent     = m_evts[0];
                ZeroMemory(m_fni[0].buffer, FNI_MAX_NUM * FNI_SIZE);

                if (!ReadDirectoryChangesExW(
                        reinterpret_cast<HANDLE>(m_fni[0].hDevice),
                        m_fni[0].buffer, FNI_MAX_NUM * FNI_SIZE, TRUE,
                        FILE_NOTIFY_CHANGE_FILE_NAME |
                            FILE_NOTIFY_CHANGE_DIR_NAME |
                            FILE_NOTIFY_CHANGE_CREATION,
                        nullptr, m_fni[0].overlap, nullptr,
                        ReadDirectoryNotifyExtendedInformation)) {
                    m_logger->error("Read directory changes error: {}",
                                    GetLastError());
                    CloseHandle(m_evts[0]);
                    CloseHandle(reinterpret_cast<HANDLE>(m_fni[0].hDevice));
                }
                break;
            }
            case WAIT_OBJECT_0 + 1:
                // TODO: userStartMenuPath
                break;
            case WAIT_OBJECT_0 + 2:
                // TODO: systemDesktopPath
                break;
            case WAIT_OBJECT_0 + 3:
                // TODO: systemStartMenuPath
                break;
            case WAIT_TIMEOUT:
                break;
            default:
                m_logger->error("Wait error: {}", GetLastError());
                m_stop = true;
                break;
            }
        }
    });

    m_logger->debug("Booted");

    return 0;
}

std::vector<SearchResult> SearchService::PrefixMatch(const QString &keyword) {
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

int SearchService::getJournalData() {
#ifdef _WIN32
    HANDLE           device        = INVALID_HANDLE_VALUE;
    USN_JOURNAL_DATA journalData   = {0};
    DWORD            bytesReturned = 0;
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

    m_journalData.nxtUsn = static_cast<int64_t>(journalData.NextUsn);
    m_journalData.minMajorVersion =
        static_cast<uint16_t>(journalData.MinSupportedMajorVersion);
    m_journalData.maxMajorVersion =
        static_cast<uint16_t>(journalData.MaxSupportedMajorVersion);
    m_journalData.usnJournalID = static_cast<int64_t>(journalData.UsnJournalID);

    m_logger->debug("Next USN: {}", m_journalData.nxtUsn);
    m_logger->debug("min: {}", m_journalData.minMajorVersion);
    m_logger->debug("max: {}", m_journalData.maxMajorVersion);
    m_logger->debug("usnID: {}", m_journalData.usnJournalID);

    CloseHandle(device);
    return 0;
#else
    return -1;
#endif // _WIN32
}

void SearchService::syncUSN(int64_t lastUSN) {
#ifdef _WIN32
    auto nxtUSN = m_journalData.nxtUsn;
    if (nxtUSN > lastUSN) {
        // Synchronize applications
        m_logger->debug("Start enumerate USN secion: {}-{}", lastUSN, nxtUSN);
        if (0 != enumerateUSNSection({lastUSN, nxtUSN})) {
            m_logger->error("Failed to enumerate USN section: {}-{}", lastUSN,
                            nxtUSN);
        }
    }

    updateUSN(nxtUSN);
#endif // _WIN32
}

int SearchService::updateUSN(int64_t nxtUSN) {
#ifdef _WIN32
    if (0 != m_searchRepo->UpdateLastUSN(nxtUSN)) {
        m_logger->error("Failed to update USN");
        return -1;
    }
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

bool SearchService::buildFullPath(
    const std::unordered_map<uint64_t, USNRecord> &recordMap,
    const USNRecord &record, std::string &path) {
#ifdef _WIN32
    bool                     valid = false;
    std::vector<std::string> track;
    uint64_t                 pfrn = 0;

    track.push_back(record.fileName);

    auto it = recordMap.find(record.pfrn);
    while (it != recordMap.end()) {
        pfrn = it->second.pfrn;
        track.push_back(it->second.fileName);
        it = recordMap.find(it->second.pfrn);
    }

    auto base = m_interest.find(pfrn);
    if (base == m_interest.end()) {
        m_logger->warn("Not us interested: {}, top pfrn: {}", record.fileName,
                       pfrn);
        return false;
    }

    std::reverse(track.begin(), track.end());

    std::filesystem::path interestPath(base->second);
    for (const auto &piece : track)
        interestPath /= piece;

    path.assign(interestPath.string());
    return true;
#else
    return false;
#endif // _WIN32
}

int SearchService::enumerateUSNSection(std::tuple<int64_t, int64_t> section) {
#ifdef _WIN32
    QDir cacheDir(std::filesystem::current_path().append(CACHE_PATH));
    if (!cacheDir.exists()) {
        if (!cacheDir.mkdir(".")) {
            m_logger->error("Failed to create cache dir");
            return -1;
        }
    }

    const auto [lowUsn, highUsn] = section;
    HANDLE device                = INVALID_HANDLE_VALUE;
    device = CreateFileW(L"\\\\.\\C:", GENERIC_READ,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         OPEN_EXISTING, 0, nullptr);
    if (INVALID_HANDLE_VALUE == device) {
        m_logger->error("Create device handle failed: {}", GetLastError());
        return -1;
    }

    READ_USN_JOURNAL_DATA readData = {0};
    readData.StartUsn              = lowUsn;
    // Delete force -> USN_REASON_FILE_DELETE
    // Move file to bin -> USN_REASON_RENAME_OLD_NAME
    // Move directory to bin -> USN_REASON_CLOSE & USN_REASON_SECURITY_CHANGE
    readData.ReasonMask = USN_REASON_RENAME_OLD_NAME | USN_REASON_FILE_DELETE |
                          USN_REASON_FILE_CREATE | USN_REASON_RENAME_NEW_NAME |
                          USN_REASON_CLOSE | USN_REASON_SECURITY_CHANGE;
    readData.MinMajorVersion = m_journalData.minMajorVersion;
    readData.MaxMajorVersion = m_journalData.maxMajorVersion;
    readData.UsnJournalID    = m_journalData.usnJournalID;

    BYTE buffer[USN_RECORD_MAX_NUM * USN_RECORD_SIZE] = {0};
    std::unordered_map<uint64_t, USNRecord> validRecords;

    auto                                    roughFilter = [](DWORD attr) {
        // We focus on `create, delete` for `directory` and `common file`
        return (attr & static_cast<DWORD>(FILE_ATTRIBUTE_DIRECTORY |
                                          FILE_ATTRIBUTE_ARCHIVE));
    };

    bool reachedHighUSN = false;
    while (!reachedHighUSN) {
        DWORD bytesReturned = 0;
        auto  rc = DeviceIoControl(device, FSCTL_READ_USN_JOURNAL, &readData,
                                   sizeof(readData), buffer, sizeof(buffer),
                                   &bytesReturned, nullptr);
        if (!rc) {
            if (ERROR_HANDLE_EOF == GetLastError()) {
                m_logger->debug("EOF");
                break;
            }

            m_logger->error("FSCTL_READ_USN_JOURNAL error: {}", GetLastError());
            break;
        }

        auto  nextSart    = *reinterpret_cast<USN *>(buffer);

        BYTE *p           = buffer + sizeof(USN);
        DWORD remainBytes = bytesReturned - sizeof(USN);

        while (remainBytes > 0) {
            auto *r = reinterpret_cast<USN_RECORD *>(p);

            // Capabilities based on MajorVersion
            if (r->MajorVersion == 3) {
                auto *record = reinterpret_cast<USN_RECORD_V3 *>(p);

                if (static_cast<int64_t>(record->Usn) >= highUsn) {
                    m_logger->debug("Reached highest USN: {}",
                                    static_cast<int64_t>(record->Usn));
                    reachedHighUSN = true;
                    break;
                }

                if (roughFilter(record->FileAttributes)) {
                    USNRecord item;
                    item.usn    = static_cast<int64_t>(record->Usn);
                    item.reason = static_cast<int64_t>(record->Reason);
                    item.frn    = *reinterpret_cast<uint64_t *>(
                        &record->FileReferenceNumber);
                    item.pfrn = *reinterpret_cast<uint64_t *>(
                        &record->ParentFileReferenceNumber);
                    item.fileAttr =
                        static_cast<int64_t>(record->FileAttributes);
                    item.fileName = U16ToU8(std::move(
                        std::wstring(reinterpret_cast<WCHAR *>(
                                         reinterpret_cast<BYTE *>(record) +
                                         record->FileNameOffset),
                                     record->FileNameLength / sizeof(WCHAR))));

                    m_logger->debug("frn: {}, pfrn: {}, name: {}", item.frn,
                                    item.pfrn, item.fileName);
                    // Update with latestest item
                    validRecords[item.frn] = item;
                }
            }

            p += r->RecordLength;
            remainBytes -= r->RecordLength;
        }

        readData.StartUsn = nextSart;
    }

    auto directoryFilter = [](int64_t attr) {
        return attr & static_cast<int64_t>(FILE_ATTRIBUTE_DIRECTORY);
    };

    auto newFileFilter = [](int64_t reason) {
        return reason & static_cast<int64_t>(USN_REASON_FILE_CREATE);
    };

    auto delFileFilter = [](int64_t reason) {
        return reason & static_cast<int64_t>(USN_REASON_FILE_DELETE);
    };

    std::vector<SearchData>  newRecords;
    std::vector<std::string> delRecords;
    char                     cacheIconPath[_MAX_PATH] = {0};
    for (const auto [_, record] : validRecords) {
        if (directoryFilter(record.fileAttr))
            continue;

        // Build full path
        std::string fullPath;
        if (!buildFullPath(validRecords, record, fullPath)) {
            m_logger->error("Failed to construct full path for {}",
                            record.fileName.c_str());
            continue;
        }

        m_logger->debug("Got full path: {}", fullPath);

        if (newFileFilter(record.reason)) {
            m_logger->debug("add: {}", record.fileName);

            SearchData data;
            snprintf(data.name, sizeof(data.name), "%s",
                     record.fileName.c_str());
            snprintf(data.path, sizeof(data.path), "%s", fullPath.c_str());

            memset(cacheIconPath, 0, sizeof(cacheIconPath));
            snprintf(cacheIconPath, sizeof(cacheIconPath), "%s/%llu.png",
                     cacheDir.absolutePath().toUtf8().data(),
                     HashBytes(data.name, strlen(data.name)));

            if (!cacheFileIcon(data.path, cacheIconPath)) {
                m_logger->warn("Failed to cache application icon: {}",
                               cacheIconPath);
                continue;
            }

            newRecords.push_back(data);
        } else if (delFileFilter(record.reason)) {
            m_logger->debug("del: {}", record.fileName);
            delRecords.push_back(record.fileName);
        }
    }

    int drc = m_searchRepo->BatchDeleteByName(delRecords);
    if (0 != drc) {
        m_logger->error("BatchDelete failed");
    }

    int irc = m_searchRepo->BatchInsert(newRecords);
    if (0 != irc) {
        m_logger->error("BatchInsert failed");
    }

    (void)CloseHandle(device);

    return irc == 0 && drc == 0 ? 0 : -1;
#else
    return -1;
#endif // _WIN32
}
