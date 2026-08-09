#pragma once
#include "sqlite3.h"
#include <spdlog/spdlog.h>
#include <string>
#include <vector>

#define MAX_APP_NAME 128
#define MAX_APP_PATH 256
#define MAX_APP_ICON 256

typedef struct _SearchData {
    char name[MAX_APP_NAME];
    char path[MAX_APP_PATH];
    char icon[MAX_APP_ICON];
} SearchData;

class SearchRepository {
  public:
    SearchRepository()          = default;
    virtual ~SearchRepository() = default;

  public:
    virtual int  Init(const char *path)                                    = 0;

    virtual void DeInit()                                                  = 0;

    virtual int  InsertOne(const SearchData &record)                       = 0;

    virtual int  BatchInsert(const std::vector<SearchData> &records)       = 0;

    virtual int  DeleteByName(const std::string &name)                     = 0;

    virtual int  BatchDeleteByName(const std::vector<std::wstring> &names) = 0;

    virtual int  UpdateByName(const std::string &name,
                              const SearchData  &record)                   = 0;

    virtual int  GetOne(const std::string &name, SearchData &record)       = 0;

    virtual int  PrefixMatch(const std::string       &keyword,
                             std::vector<SearchData> &outputs)             = 0;

  protected:
    std::string m_path;
};

class SearchSQLiteRepository : public SearchRepository {
  public:
    SearchSQLiteRepository(std::shared_ptr<spdlog::logger>);
    ~SearchSQLiteRepository();

  public:
    int     Init(const char *path) override;

    void    DeInit() override;

    int     InsertOne(const SearchData &record) override;

    int     BatchInsert(const std::vector<SearchData> &records) override;

    int     DeleteByName(const std::string &name) override;

    int     BatchDeleteByName(const std::vector<std::wstring> &names) override;

    int     UpdateByName(const std::string &name,
                         const SearchData  &record) override;

    int     GetOne(const std::string &name, SearchData &record) override;

    int     PrefixMatch(const std::string       &keyword,
                        std::vector<SearchData> &outputs) override;

    int64_t GetLastUSN();

    int     UpdateLastUSN(int64_t nxtUSN);

  private:
    int getSchemaVersion();

    int createTables();

    int beginTransaction();

    int commit();

    int rollback();

  private:
    sqlite3                        *m_db;
    std::shared_ptr<spdlog::logger> m_logger;
};
