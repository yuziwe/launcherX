#pragma once
#include "search_repo.h"
#include <QIcon>
#include <QString>
#include <vector>

typedef struct _SearcResult {
    QIcon   icon;
    QString content;
} SearcResult;

class SearchService {
  public:
    SearchService(std::shared_ptr<SearchRepository> repo);
    virtual ~SearchService() = default;

  public:
    int                      Init();

    std::vector<SearcResult> PrefixMatch(const QString &keyword);

  private:
    std::shared_ptr<SearchRepository> m_searchRepo;
};
