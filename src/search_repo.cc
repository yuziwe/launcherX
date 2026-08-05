#include "search_repo.h"

#define SQLITE_STATEMENT_LEN 128
#define SQLITE_SCHEMA_MINVER 1
#define SQLITE_SCHEMA_TABLE  "schema_version"
#define SQLITE_APP_TABLE     "launcher_x"
#define ARRAY_SIZE(x)        (sizeof(x) / sizeof(x[0]))

SearchSQLiteRepository::SearchSQLiteRepository(
    std::shared_ptr<spdlog::logger> logger)
    : m_db(nullptr), m_logger(logger) {}

SearchSQLiteRepository::~SearchSQLiteRepository() {
    if (m_db) {
        sqlite3_close(m_db);
    }
}

int SearchSQLiteRepository::getSchemaVersion() {
    int           rc                        = 0;
    int           version                   = 0;
    sqlite3_stmt *stmt                      = NULL;
    char          sql[SQLITE_STATEMENT_LEN] = {0};

    (void)sqlite3_snprintf(sizeof(sql), sql, "SELECT version FROM %s;",
                           SQLITE_SCHEMA_TABLE);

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

int SearchSQLiteRepository::createTables() {
    int           rc                           = 0;
    sqlite3_stmt *stmt                         = NULL;
    char          sql[3][SQLITE_STATEMENT_LEN] = {0};
    int           success                      = 0;

    (void)sqlite3_snprintf(SQLITE_STATEMENT_LEN, sql[0],
                           "CREATE TABLE IF NOT EXISTS %s ("
                           "version INTEGER NOT NULL"
                           ");",
                           SQLITE_SCHEMA_TABLE);

    (void)sqlite3_snprintf(SQLITE_STATEMENT_LEN, sql[1],
                           "INSERT INTO %s VALUES (%d);", SQLITE_SCHEMA_TABLE,
                           SQLITE_SCHEMA_MINVER);

    (void)sqlite3_snprintf(SQLITE_STATEMENT_LEN, sql[2],
                           "CREATE TABLE IF NOT EXISTS %s ("
                           "id INTEGER NOT NULL PRIMARY KEY,"
                           "app_name TEXT,"
                           "app_path TEXT,"
                           "app_icon TEXT UNIQUE"
                           ");",
                           SQLITE_APP_TABLE);

    m_logger->debug("createTables start");

    while (success < ARRAY_SIZE(sql)) {
        rc = sqlite3_prepare_v2(m_db, (char *)sql[success],
                                SQLITE_STATEMENT_LEN, &stmt, NULL);
        if (SQLITE_OK != rc) {
            m_logger->error("Compile SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        rc = sqlite3_step(stmt);
        if (SQLITE_DONE != rc) {
            m_logger->error("Evalute SQL failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        rc = sqlite3_reset(stmt);
        if (SQLITE_OK != rc) {
            m_logger->error("Reset failed: {}", sqlite3_errmsg(m_db));
            break;
        }

        success++;
    }

    if (NULL != stmt) {
        rc = sqlite3_finalize(stmt);
        if (SQLITE_OK != rc) {
            m_logger->error("Finalize failed: {}", sqlite3_errmsg(m_db));
            return rc;
        }
    }

    return success == ARRAY_SIZE(sql) ? 0 : -1;
}

int SearchSQLiteRepository::Init(const char *path) {
    int rc      = 0;
    int version = 0;

    m_path      = path;

    rc          = sqlite3_open(m_path.c_str(), &m_db);
    if (SQLITE_OK != rc) {
        m_logger->error("Open sqlite file failed: {}", sqlite3_errmsg(m_db));
        return rc;
    }

    version = getSchemaVersion();
    if (version < SQLITE_SCHEMA_MINVER) {
        rc = createTables();
        if (rc < 0) {
            m_logger->error("Create table failed: {}", rc);
            return rc;
        }
    }

    return rc;
}

int SearchSQLiteRepository::InsertOne(const SearchData &record) {
    // TODO
    return 0;
}

int SearchSQLiteRepository::DeleteById(int id) {
    // TODO
    return 0;
}

int SearchSQLiteRepository::DeleteByName(const std::string &name) {
    // TODO
    return 0;
}

int SearchSQLiteRepository::UpdateById(int id, const SearchData &record) {
    // TODO
    return 0;
}

int SearchSQLiteRepository::UpdateByName(const std::string &name,
                                         const SearchData  &record) {
    // TODO
    return 0;
}

int SearchSQLiteRepository::GetOne(const std::string &name) {
    // TODO
    return 0;
}

int SearchSQLiteRepository::FuzzyMatch(const std::string       &keyword,
                                       std::vector<SearchData> &outputs) {
    // TODO
    return 0;
}

int SearchSQLiteRepository::BatchInsert(const std::vector<SearchData> records) {
    // TODO
    return 0;
}