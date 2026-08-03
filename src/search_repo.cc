#include "search_repo.h"

SearchSQLiteRepository::SearchSQLiteRepository() : m_db(nullptr) {}

SearchSQLiteRepository::~SearchSQLiteRepository() {
    if (m_db) {
        sqlite3_close(m_db);
    }
}

int SearchSQLiteRepository::Init(const char *path) {
    m_path = path;
    return sqlite3_open(m_path.c_str(), &m_db);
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