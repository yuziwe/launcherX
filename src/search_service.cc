#include "search_service.h"

SearchService::SearchService(std::shared_ptr<SearchRepository> repo)
    : m_searchRepo(repo) {}

int SearchService::Init() {
    // TODO
    return 0;
}

std::vector<SearcResult> SearchService::PrefixMatch(const QString &keyword) {
    return {};
}
