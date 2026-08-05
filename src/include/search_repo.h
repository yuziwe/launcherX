#pragma once
#include "sqlite3.h"
#include <spdlog/spdlog.h>
#include <string>
#include <vector>

#define MAX_APP_NAME 128
#define MAX_APP_PATH 256
#define MAX_APP_ICON 256

typedef struct _SearchData {
    int  id;
    char name[MAX_APP_NAME];
    char path[MAX_APP_PATH];
    char icon[MAX_APP_ICON];
} SearchData;

class SearchRepository {
  public:
    SearchRepository()          = default;
    virtual ~SearchRepository() = default;

  public:
    virtual int Init(const char *path)                             = 0;

    virtual int InsertOne(const SearchData &record)                = 0;

    virtual int DeleteById(int id)                                 = 0;

    virtual int DeleteByName(const std::string &name)              = 0;

    virtual int UpdateById(int id, const SearchData &record)       = 0;

    virtual int UpdateByName(const std::string &name,
                             const SearchData  &record)            = 0;

    virtual int GetOne(const std::string &name)                    = 0;

    virtual int FuzzyMatch(const std::string       &keyword,
                           std::vector<SearchData> &outputs)       = 0;

    virtual int BatchInsert(const std::vector<SearchData> records) = 0;

  protected:
    std::string m_path;
};

class SearchSQLiteRepository : public SearchRepository {
  public:
    SearchSQLiteRepository(std::shared_ptr<spdlog::logger>);
    ~SearchSQLiteRepository();

  public:
    int Init(const char *path) override;

    int InsertOne(const SearchData &record) override;

    int DeleteById(int id) override;

    int DeleteByName(const std::string &name) override;

    int UpdateById(int id, const SearchData &record) override;

    int UpdateByName(const std::string &name,
                     const SearchData  &record) override;

    int GetOne(const std::string &name) override;

    int FuzzyMatch(const std::string       &keyword,
                   std::vector<SearchData> &outputs) override;

    int BatchInsert(const std::vector<SearchData> records) override;

  private:
    int getSchemaVersion();

    int createTables();

  private:
    sqlite3                        *m_db;
    std::shared_ptr<spdlog::logger> m_logger;
};
