#ifndef READINGPROGRESS_H
#define READINGPROGRESS_H

#include "librarytypes.h"

#include <QHash>
#include <QObject>
#include <QString>

class QTimer;

class ReadingProgress : public QObject
{
    Q_OBJECT
public:
    static ReadingProgress *instance();
    QString storePath() const;

    ChapterProgress chapterProgress(const QString &chapterPath) const;
    void setChapterProgress(const QString &chapterPath,
                            int lastPage,
                            int pageCount,
                            bool completed);

    QString lastChapterForSeries(const QString &seriesPath) const;
    void setLastChapterForSeries(const QString &seriesPath,
                                 const QString &chapterPath);

    ReadState readState(const QString &chapterPath) const;
    QList<SeriesProgress> recentlyReadSeries(int limit = 12) const;

    void sync();

signals:
    void progressChanged(const QString &seriesPath, const QString &chapterPath);

private:
    explicit ReadingProgress(QObject *parent = 0);
    QString canonicalize(const QString &path) const;
    void loadFromDisk();
    void scheduleSync();
    QString seriesPathForChapter(const QString &chapterPath) const;

    QHash<QString, ChapterProgress> m_chapters;
    QHash<QString, SeriesProgress> m_series;
    QTimer *m_syncTimer;
    QString m_storePath;
};

#endif // READINGPROGRESS_H
