#include "common.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTreeView>
#include <QtGlobal>

namespace {

bool directoryIsWritable(const QString &dir)
{
    QFileInfo info(dir);
    if (!info.isDir())
        return false;
    const QString probe = QDir(dir).filePath(QStringLiteral(".mangaviewer-write-test"));
    QFile f(probe);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.close();
    f.remove();
    return true;
}

void copyDefaultIfMissing(const QString &fileName, const QString &destDir)
{
    const QString dest = QDir(destDir).filePath(fileName);
    if (QFile::exists(dest))
        return;
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList sources = {
        QDir(appDir).filePath(fileName),
        QDir(appDir).filePath(QStringLiteral("resources/") + fileName),
    };
    for (const QString &src : sources) {
        if (QFile::exists(src) && src != dest)
            QFile::copy(src, dest);
    }
}

} // namespace

QString runtimeConfigFile(const QString &fileName)
{
    static QString cachedDir;
    if (cachedDir.isEmpty()) {
        const QString appDir = QCoreApplication::applicationDirPath();
        // AppImage FUSE mounts are read-only. APPIMAGE_EXTRACT_AND_RUN unpacks
        // to a writable temp dir, which would otherwise look portable and lose
        // settings when the extract directory is deleted.
        const bool runningAsAppImage = qEnvironmentVariableIsSet("APPIMAGE");
        if (!runningAsAppImage && directoryIsWritable(appDir)) {
            cachedDir = appDir;
        } else {
            if (QCoreApplication::applicationName().isEmpty())
                QCoreApplication::setApplicationName(QStringLiteral("mangaviewer"));
            QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            if (dataDir.isEmpty())
                dataDir = QDir::home().filePath(QStringLiteral(".local/share/mangaviewer"));
            QDir().mkpath(dataDir);
            cachedDir = dataDir;
        }
    }
    copyDefaultIfMissing(fileName, cachedDir);
    return QDir(cachedDir).filePath(fileName);
}

QString runtimeDataFile(const QString &fileName)
{
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        QDir(appDir).filePath(fileName),
        QDir(appDir).filePath(QStringLiteral("resources/") + fileName),
        runtimeConfigFile(fileName),
    };
    for (const QString &candidate : candidates) {
        if (QFile::exists(candidate))
            return candidate;
    }
    return QDir(appDir).filePath(fileName);
}
inline QChar getNextChar(const QString &s, int location)
{
    return (location < s.length()) ? s.at(location) : QChar();
}


//*** this function is copied from qfilesystemmodule.cpp ***
// thanks to the author
int natureCompare(const QString &s1, const QString &s2)
{
    for (int l1 = 0, l2 = 0; l1 <= s1.count() && l2 <= s2.count(); ++l1, ++l2) {
        // skip spaces, tabs and 0's
        QChar c1 = getNextChar(s1, l1);
        while (c1.isSpace())
            c1 = getNextChar(s1, ++l1);
        QChar c2 = getNextChar(s2, l2);
        while (c2.isSpace())
            c2 = getNextChar(s2, ++l2);

        if (c1.isDigit() && c2.isDigit()) {
            while (c1.digitValue() == 0)
                c1 = getNextChar(s1, ++l1);
            while (c2.digitValue() == 0)
                c2 = getNextChar(s2, ++l2);

            int lookAheadLocation1 = l1;
            int lookAheadLocation2 = l2;
            int currentReturnValue = 0;
            // find the last digit, setting currentReturnValue as we go if it isn't equal
            for (
                 QChar lookAhead1 = c1, lookAhead2 = c2;
                 (lookAheadLocation1 <= s1.length() && lookAheadLocation2 <= s2.length());
                 lookAhead1 = getNextChar(s1, ++lookAheadLocation1),
                 lookAhead2 = getNextChar(s2, ++lookAheadLocation2)
                 ) {
                bool is1ADigit = !lookAhead1.isNull() && lookAhead1.isDigit();
                bool is2ADigit = !lookAhead2.isNull() && lookAhead2.isDigit();
                if (!is1ADigit && !is2ADigit)
                    break;
                if (!is1ADigit)
                    return -1;
                if (!is2ADigit)
                    return 1;
                if (currentReturnValue == 0) {
                    if (lookAhead1 < lookAhead2) {
                        currentReturnValue = -1;
                    } else if (lookAhead1 > lookAhead2) {
                        currentReturnValue = 1;
                    }
                }
            }
            if (currentReturnValue != 0)
                return currentReturnValue;
        }



        int r = QString::localeAwareCompare(c1, c2);

        if (r < 0)
            return -1;
        if (r > 0)
            return 1;
    }
    // The two strings are the same (02 == 2) so fall back to the normal sort
    return QString::compare(s1, s2);
}


bool fileNameLessThan(const QString &s1,const QString &s2)
{

    return natureCompare(s1,s2)<0;
}
