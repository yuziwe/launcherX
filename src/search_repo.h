#include "sqlite3.h"

class SearchRepository {
  public:
    SearchRepository();
    ~SearchRepository();

    int Init();

  private:
    sqlite3 *m_db;
};
