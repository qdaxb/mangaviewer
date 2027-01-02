#ifndef COMMON_H
#define COMMON_H
#include <QString>
#include <QRegExp>
#include <QDebug>
#include <QStringList>
namespace Manga{
enum splitType{SPLIT_AUTO,SPLIT_NONE,SPLIT_ALWAYS};
}
template <typename T>
class Singleton
{
public:
    Singleton()
    {
    }

    virtual ~Singleton()
    {
    }

    static T* getInstance()
    {
        static T instance;
        return &instance;
    }
};
bool fileNameLessThan(const QString &s1, const QString &s2);

// Path to a runtime file (settings.ini, shortcuts.xml). Prefers
// applicationDirPath() when that directory is writable; otherwise
// QStandardPaths::AppDataLocation (~/.local/share/mangaviewer/).
// Copies a default from the binary directory when the dest is missing.
QString runtimeConfigFile(const QString &fileName);

// Read-only data (readme.html): applicationDirPath first, then config dir.
QString runtimeDataFile(const QString &fileName);
#endif // COMMON_H
