#include <QIcon>
#include <QString>
#include <vector>

typedef struct _SearcResult {
    QIcon   icon;
    QString content;
} SearcResult;

class SearchModel {
  public:
  
    void Init();

    std::vector<SearcResult> FuzzyMatch(const QString &keyword);
};