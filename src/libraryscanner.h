#ifndef LIBRARYSCANNER_H
#define LIBRARYSCANNER_H

#include <QObject>
#include <QStringList>
#include <QAtomicInt>
#include "librarytypes.h"

class LibraryScanner : public QObject
{
    Q_OBJECT
public:
    explicit LibraryScanner(QObject *parent = 0);
    void setRoots(const QStringList &roots);
    void scan();
    void cancel();
    bool isScanning() const;

signals:
    void seriesFound(const SeriesInfo &series);
    void rootFailed(const QString &root, const QString &reason);
    void scanFinished();

private:
    void runScan(int generation, QStringList roots);
    SeriesInfo buildSeries(const QString &seriesPath,
                           const QString &libraryRoot,
                           const QList<ChapterInfo> &chapters) const;
    static QString identityPath(const QString &path);

    QStringList m_roots;
    QAtomicInt m_generation;
    QAtomicInt m_scanning;
};

#endif // LIBRARYSCANNER_H
