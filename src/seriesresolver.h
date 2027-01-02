#ifndef SERIESRESOLVER_H
#define SERIESRESOLVER_H

#include "librarytypes.h"
#include <QList>
#include <QString>

class SeriesResolver
{
public:
    static PathKind classify(const QString &path);
    static bool folderHasImages(const QString &dirPath);
    static QList<ChapterInfo> listChapters(const QString &seriesRoot);
    static QString resolveOpenPath(const QString &path,
                                   const QString &lastChapterHint = QString());
    static QString seriesRootForChapter(const QString &chapterPath);
    static QString firstImagePath(const QString &chapterPath);
};

#endif // SERIESRESOLVER_H
