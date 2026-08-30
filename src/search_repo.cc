#include "search_repo.h"
#include "constant.h"
#include <regex>
#include <stdint.h>

SearchSQLiteRepository::SearchSQLiteRepository(
    std::shared_ptr<spdlog::logger> logger)
    : m_db(nullptr), m_logger(logger) {}

SearchSQLiteRepository::~SearchSQLiteRepository() { DeInit(); }

int SearchSQLiteRepository::getSchemaVersion() {
    int           rc                        = 0;
    int           version                   = 0;
    sqlite3_stmt *stmt                      = NULL;
    char          sql[SQLITE_STATEMENT_LEN] = {0};

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    (void)sqlite3_snprintf(sizeof(sql), sql, "SELECT schema_version FROM %s;",
                           SQLITE_META_TABLE);

    m_logger->debug("getSchemaVersion start");

    do {
        rc = sqlite3_prepare_v2(m_db, (char *)sql, sizeof(sql), &stmt, NULL);
        if (SQLITE_OK != rc) {
            m_logger->error("Compile SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        rc = sqlite3_step(stmt);
        if (SQLITE_ROW != rc) {
            m_logger->error("Evalute SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        version = sqlite3_column_int(stmt, 0);
    } while (0);

    if (NULL != stmt) {
        rc = sqlite3_finalize(stmt);
        if (SQLITE_OK != rc) {
            m_logger->error("Finalize failed: {}", sqlite3_errmsg(m_db));
            return rc;
        }
    }

    return version;
}

int SearchSQLiteRepository::beginTransaction() {
    int   rc                        = 0;
    char *errMsg                    = NULL;
    char  sql[SQLITE_STATEMENT_LEN] = {0};

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    (void)sqlite3_snprintf(sizeof(sql), sql, "BEGIN TRANSACTION;");

    rc = sqlite3_exec(m_db, sql, NULL, NULL, &errMsg);
    if (SQLITE_OK != rc) {
        m_logger->error("Failed to start transaction: {}", errMsg);
        m_logger->flush();
        sqlite3_free(errMsg);
        return rc;
    }

    return 0;
}

int SearchSQLiteRepository::commit() {
    int   rc                        = 0;
    char *errMsg                    = NULL;
    char  sql[SQLITE_STATEMENT_LEN] = {0};

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    (void)sqlite3_snprintf(sizeof(sql), sql, "COMMIT;");

    rc = sqlite3_exec(m_db, sql, NULL, NULL, &errMsg);
    if (SQLITE_OK != rc) {
        m_logger->error("Failed to commit transaction: {}", errMsg);
        m_logger->flush();
        sqlite3_free(errMsg);
        return rc;
    }

    return 0;
}

int SearchSQLiteRepository::rollback() {
    int   rc                        = 0;
    char *errMsg                    = NULL;
    char  sql[SQLITE_STATEMENT_LEN] = {0};

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    (void)sqlite3_snprintf(sizeof(sql), sql, "ROLLBACK;");

    rc = sqlite3_exec(m_db, sql, NULL, NULL, &errMsg);
    if (SQLITE_OK != rc) {
        m_logger->error("Failed to rollback transaction: {}", errMsg);
        m_logger->flush();
        sqlite3_free(errMsg);
        return rc;
    }

    return 0;
}

int SearchSQLiteRepository::createTables() {
    int           rc                           = 0;
    char         *errMsg                       = NULL;
    sqlite3_stmt *stmt                         = NULL;
    char          sql[3][SQLITE_STATEMENT_LEN] = {0};
    int           success                      = 0;

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    (void)sqlite3_snprintf(SQLITE_STATEMENT_LEN, sql[0],
                           "CREATE TABLE IF NOT EXISTS %s ("
                           "schema_version INTEGER NOT NULL,"
                           "last_usn_number INTEGER NOT NULL"
                           ");",
                           SQLITE_META_TABLE);

    (void)sqlite3_snprintf(SQLITE_STATEMENT_LEN, sql[1],
                           "INSERT INTO %s VALUES (%d, %lld);",
                           SQLITE_META_TABLE, SQLITE_META_MINVER,
                           static_cast<int64_t>(SQLITE_USN_DEFAULT));

    // TODO: Use external content table schema
    (void)sqlite3_snprintf(SQLITE_STATEMENT_LEN, sql[2],
                           "CREATE VIRTUAL TABLE IF NOT EXISTS %s USING fts5"
                           "(app_name, app_path, app_icon, valid);",
                           SQLITE_APP_TABLE);

    m_logger->debug("createTables start");

    if (0 != beginTransaction()) {
        return -1;
    }

    while (success < ARRAY_SIZE(sql)) {
        rc = sqlite3_exec(m_db, sql[success], NULL, NULL, &errMsg);
        if (SQLITE_OK != rc) {
            m_logger->error("Execute SQL failed: {}, succeed: {}", errMsg,
                            success);
            m_logger->flush();
            sqlite3_free(errMsg);
            break;
        }

        success++;
    }

    if (success != ARRAY_SIZE(sql)) {
        return rollback();
    }

    return commit();
}

int SearchSQLiteRepository::Init(const char *path) {
    int rc      = 0;
    int version = 0;

    m_path      = path;

    if (NULL != m_db) {
        this->DeInit();
    }

    rc = sqlite3_open(m_path.c_str(), &m_db);
    if (SQLITE_OK != rc) {
        m_logger->error("Open sqlite file failed: {}", sqlite3_errmsg(m_db));
        return rc;
    }

    version = getSchemaVersion();
    if (version < SQLITE_META_MINVER) {
        rc = createTables();
        if (rc < 0) {
            m_logger->error("Create table failed: {}", rc);
            return rc;
        }
    }

    return rc;
}

void SearchSQLiteRepository::DeInit() {
    if (m_db) {
        if (SQLITE_OK != sqlite3_close(m_db)) {
            m_logger->error("Failed to close database: {}",
                            sqlite3_errmsg(m_db));
        }
        m_db = nullptr;
    }
}

int SearchSQLiteRepository::InsertOne(const SearchData &record) {
    int           rc                        = 0;
    sqlite3_stmt *stmt                      = NULL;
    char          sql[SQLITE_STATEMENT_LEN] = {0};

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    std::string convertName =
        std::regex_replace(record.name, std::regex("'"), "''");
    std::string convertPath =
        std::regex_replace(record.path, std::regex("'"), "''");

    (void)sqlite3_snprintf(sizeof(sql), sql,
                           "INSERT INTO %s"
                           "(app_name, app_path, app_icon, valid)"
                           "VALUES ('%s', '%s', '%s', 1);",
                           SQLITE_APP_TABLE, convertName.c_str(),
                           convertPath.c_str(), record.icon);

    do {
        rc = sqlite3_prepare_v2(m_db, sql, sizeof(sql), &stmt, NULL);
        if (SQLITE_OK != rc) {
            m_logger->error("Compile SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        rc = sqlite3_step(stmt);
        if (SQLITE_DONE != rc) {
            m_logger->error("Evalute SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }
    } while (0);

    if (NULL != stmt) {
        rc = sqlite3_finalize(stmt);
        if (SQLITE_OK != rc) {
            m_logger->error("Finalize failed: {}", sqlite3_errmsg(m_db));
            return rc;
        }
    }

    return rc;
}

int SearchSQLiteRepository::BatchInsert(
    const std::vector<SearchData> &records) {
    int   rc                        = 0;
    char *errMsg                    = NULL;
    char  sql[SQLITE_STATEMENT_LEN] = {0};
    int   success                   = 0;

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    if (records.empty())
        return 0;

    if (0 != beginTransaction()) {
        return -1;
    }

    for (const auto &record : records) {
        memset(sql, 0, sizeof(sql));

        std::string convertName =
            std::regex_replace(record.name, std::regex("'"), "''");
        std::string convertPath =
            std::regex_replace(record.path, std::regex("'"), "''");

        (void)sqlite3_snprintf(sizeof(sql), sql,
                               "INSERT INTO %s(app_name, app_path, app_icon, "
                               "valid) VALUES ('%s', '%s', '%s', %d)",
                               SQLITE_APP_TABLE, convertName.c_str(),
                               convertPath.c_str(), record.icon, 1);

        rc = sqlite3_exec(m_db, sql, NULL, NULL, &errMsg);
        if (SQLITE_OK != rc) {
            m_logger->error("Execute SQL failed: {}", errMsg);
            m_logger->flush();
            sqlite3_free(errMsg);
            break;
        }

        success++;
    }

    if (success != records.size()) {
        return rollback();
    }

    return commit();
}

int SearchSQLiteRepository::DeleteByName(const std::string &name) {
    int           rc                        = 0;
    sqlite3_stmt *stmt                      = NULL;
    char          sql[SQLITE_STATEMENT_LEN] = {0};

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    std::string convertName = std::regex_replace(name, std::regex("'"), "''");

    (void)sqlite3_snprintf(sizeof(sql), sql,
                           "UPDATE %s SET valid = 0 WHERE app_name = '%s';",
                           SQLITE_APP_TABLE, convertName.c_str());

    do {
        rc = sqlite3_prepare_v2(m_db, sql, sizeof(sql), &stmt, NULL);
        if (SQLITE_OK != rc) {
            m_logger->error("Compile SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        rc = sqlite3_step(stmt);
        if (SQLITE_DONE != rc) {
            m_logger->error("Evalute SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }
    } while (0);

    if (NULL != stmt) {
        rc = sqlite3_finalize(stmt);
        if (SQLITE_OK != rc) {
            m_logger->error("Finalize failed: {}", sqlite3_errmsg(m_db));
            return rc;
        }
    }

    return 0;
}

int SearchSQLiteRepository::BatchDeleteByName(
    const std::vector<std::string> &names) {
    int           rc                        = 0;
    char         *errMsg                    = nullptr;
    sqlite3_stmt *stmt                      = NULL;
    char          sql[SQLITE_STATEMENT_LEN] = {0};
    int           success                   = 0;

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    if (names.empty())
        return 0;

    if (0 != beginTransaction()) {
        return -1;
    }

    for (const auto &name : names) {
        memset(sql, 0, sizeof(sql));

        std::string convertName =
            std::regex_replace(name, std::regex("'"), "''");

        (void)sqlite3_snprintf(sizeof(sql), sql,
                               "UPDATE %s SET valid = 0 WHERE app_name = '%s';",
                               SQLITE_APP_TABLE, convertName.c_str());

        rc = sqlite3_exec(m_db, sql, NULL, NULL, &errMsg);
        if (SQLITE_OK != rc) {
            m_logger->error("Execute SQL failed: {}", errMsg);
            m_logger->flush();
            sqlite3_free(errMsg);
            break;
        }

        success++;
    }

    if (success != names.size()) {
        return rollback();
    }

    return commit();
}

int SearchSQLiteRepository::UpdateByName(const std::string &name,
                                         const SearchData  &record) {
    int           rc                        = 0;
    sqlite3_stmt *stmt                      = NULL;
    char          sql[SQLITE_STATEMENT_LEN] = {0};

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    std::string convertOldName =
        std::regex_replace(name, std::regex("'"), "''");
    std::string convertNewName =
        std::regex_replace(record.name, std::regex("'"), "''");
    std::string convertNewPath =
        std::regex_replace(record.path, std::regex("'"), "''");

    (void)sqlite3_snprintf(sizeof(sql), sql,
                           "UPDATE %s SET "
                           "app_name = '%s',"
                           "app_path = '%s',"
                           "app_icon = '%s' WHERE app_name = '%s';",
                           SQLITE_APP_TABLE, convertNewName.c_str(),
                           convertNewPath.c_str(), record.icon,
                           convertOldName.c_str());

    do {
        rc = sqlite3_prepare_v2(m_db, sql, sizeof(sql), &stmt, NULL);
        if (SQLITE_OK != rc) {
            m_logger->error("Compile SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        rc = sqlite3_step(stmt);
        if (SQLITE_DONE != rc) {
            m_logger->error("Evalute SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }
    } while (0);

    if (NULL != stmt) {
        rc = sqlite3_finalize(stmt);
        if (SQLITE_OK != rc) {
            m_logger->error("Finalize failed: {}", sqlite3_errmsg(m_db));
            return rc;
        }
    }

    return 0;
}

int SearchSQLiteRepository::GetOne(const std::string &name,
                                   SearchData        &record) {
    int           rc                        = 0;
    sqlite3_stmt *stmt                      = NULL;
    char          sql[SQLITE_STATEMENT_LEN] = {0};
    char         *appName                   = NULL;
    char         *appPath                   = NULL;
    char         *appIcon                   = NULL;

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    std::string convertName = std::regex_replace(name, std::regex("'"), "''");

    (void)sqlite3_snprintf(sizeof(sql), sql,
                           "SELECT app_name, app_path, app_icon FROM %s "
                           "WHERE valid = 1 AND app_name = '%s'",
                           SQLITE_APP_TABLE, convertName.c_str());

    do {
        rc = sqlite3_prepare_v2(m_db, sql, sizeof(sql), &stmt, NULL);
        if (SQLITE_OK != rc) {
            m_logger->error("Compile SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        rc = sqlite3_step(stmt);
        if (SQLITE_ROW != rc) {
            m_logger->error("Evalute SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        appName = (char *)sqlite3_column_text(stmt, 0);
        appPath = (char *)sqlite3_column_text(stmt, 1);
        appIcon = (char *)sqlite3_column_text(stmt, 2);
    } while (0);

    (void)sqlite3_snprintf(sizeof(record.name), record.name, "%s", appName);
    (void)sqlite3_snprintf(sizeof(record.path), record.path, "%s", appPath);
    (void)sqlite3_snprintf(sizeof(record.icon), record.icon, "%s", appIcon);

    if (NULL != stmt) {
        rc = sqlite3_finalize(stmt);
        if (SQLITE_OK != rc) {
            m_logger->error("Finalize failed: {}", sqlite3_errmsg(m_db));
            return rc;
        }
    }

    return 0;
}

int SearchSQLiteRepository::PrefixMatch(const std::string       &keyword,
                                        std::vector<SearchData> &outputs) {
    int                     rc                        = 0;
    sqlite3_stmt           *stmt                      = NULL;
    char                    sql[SQLITE_STATEMENT_LEN] = {0};
    const uint8_t          *appName                   = NULL;
    const uint8_t          *appPath                   = NULL;
    const uint8_t          *appIcon                   = NULL;
    std::vector<SearchData> results;
    results.reserve(SQLITE_EXPECT_MAX_NUMS);

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    std::string convertKeyword =
        std::regex_replace(keyword, std::regex("'"), "''");

    (void)sqlite3_snprintf(sizeof(sql), sql,
                           "SELECT app_name, app_path, app_icon FROM %s "
                           "WHERE valid = 1 AND app_name MATCH '%s*'",
                           SQLITE_APP_TABLE, convertKeyword.c_str());
    do {
        rc = sqlite3_prepare_v2(m_db, sql, sizeof(sql), &stmt, NULL);
        if (SQLITE_OK != rc) {
            m_logger->error("Compile SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        while (SQLITE_ROW == sqlite3_step(stmt)) {
            appName = sqlite3_column_text(stmt, 0);
            appPath = sqlite3_column_text(stmt, 1);
            appIcon = sqlite3_column_text(stmt, 2);

            SearchData data;
            memset(&data, 0, sizeof(data));

            (void)sqlite3_snprintf(sizeof(data.name), data.name, "%s", appName);
            (void)sqlite3_snprintf(sizeof(data.path), data.path, "%s", appPath);
            (void)sqlite3_snprintf(sizeof(data.icon), data.icon, "%s", appIcon);

            results.push_back(data);
        }
    } while (0);

    if (NULL != stmt) {
        rc = sqlite3_finalize(stmt);
        if (SQLITE_OK != rc) {
            m_logger->error("Finalize failed: {}", sqlite3_errmsg(m_db));
            return rc;
        }
    }

    if (SQLITE_OK == rc) {
        outputs.swap(results);
    }

    return rc;
}

int64_t SearchSQLiteRepository::GetLastUSN() {
    int           rc                        = 0;
    int64_t       lastUSN                   = 0;
    sqlite3_stmt *stmt                      = NULL;
    char          sql[SQLITE_STATEMENT_LEN] = {0};

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    (void)sqlite3_snprintf(sizeof(sql), sql, "SELECT last_usn_number FROM %s;",
                           SQLITE_META_TABLE);

    m_logger->debug("GetLastUSN start");

    do {
        rc = sqlite3_prepare_v2(m_db, (char *)sql, sizeof(sql), &stmt, NULL);
        if (SQLITE_OK != rc) {
            m_logger->error("Compile SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        rc = sqlite3_step(stmt);
        if (SQLITE_ROW != rc) {
            m_logger->error("Evalute SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        lastUSN = sqlite3_column_int64(stmt, 0);
    } while (0);

    if (NULL != stmt) {
        rc = sqlite3_finalize(stmt);
        if (SQLITE_OK != rc) {
            m_logger->error("Finalize failed: {}", sqlite3_errmsg(m_db));
            return rc;
        }
    }

    return lastUSN;
}

int SearchSQLiteRepository::UpdateLastUSN(int64_t nxtUSN) {
    int           rc                        = 0;
    int64_t       lastUSN                   = 0;
    char         *errMsg                    = nullptr;
    sqlite3_stmt *stmt                      = NULL;
    char          sql[SQLITE_STATEMENT_LEN] = {0};

    if (!m_db) {
        m_logger->error("Invalid database handle");
        return -1;
    }

    (void)sqlite3_snprintf(
        sizeof(sql), sql,
        "UPDATE %s SET last_usn_number = %lld WHERE schema_version = %d;",
        SQLITE_META_TABLE, nxtUSN, SQLITE_META_MINVER);

    rc = sqlite3_exec(m_db, sql, nullptr, nullptr, &errMsg);
    if (SQLITE_OK != rc) {
        m_logger->error("Execute SQL failed: {}", errMsg);
        m_logger->flush();
        sqlite3_free(errMsg);
        return rc;
    }

    return 0;
}
