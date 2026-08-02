#include "search_repo.h"

SearchRepository::SearchRepository() : m_db(nullptr) {}

SearchRepository::~SearchRepository() {
    if (m_db) {
        sqlite3_close(m_db);
    }
}

int SearchRepository::Init() {
    return sqlite3_open("launcherX.db", &m_db);
}
