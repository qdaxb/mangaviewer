#ifndef LIBRARYTYPES_H
#define LIBRARYTYPES_H

#include <QString>
#include <QList>
#include <QMetaType>
#include <QtGlobal>

enum class ChapterKind {
    Folder = 0,
    Archive = 1
};

enum class ReadState {
    Unread = 0,
    InProgress = 1,
    Completed = 2
};

enum class PathKind {
    Missing = 0,
    Chapter = 1,          // image folder or comic archive
    Series = 2,           // folder of chapters / volumes
    LibraryContainer = 3, // folder of series (typical Manga Folders root)
    Empty = 4
};

struct ChapterInfo {
    QString path;     // absolute path of chapter folder or archive
    QString title;    // QFileInfo(path).fileName()
    ChapterKind kind;
    int pageCount;    // acceptable image count; -1 if unknown
};

struct ChapterProgress {
    QString chapterPath;
    int lastPage;     // 0-based file index, not split-page row
    int pageCount;    // last known file count; 0 if unknown
    bool completed;
    qint64 lastReadMs; // QDateTime::currentMSecsSinceEpoch()
};

struct SeriesProgress {
    QString seriesPath;
    QString lastChapterPath;
    qint64 lastReadMs;
};

struct SeriesInfo {
    QString path;            // absolute series root
    QString title;           // folder name
    QString libraryRoot;     // Manga Folders root that contained it
    QList<ChapterInfo> chapters;
    QString coverChapterPath;
    QString lastChapterPath; // from progress store; empty if never read
    int completedCount;
    int inProgressCount;
};

Q_DECLARE_METATYPE(ChapterInfo)
Q_DECLARE_METATYPE(SeriesInfo)
Q_DECLARE_METATYPE(ChapterProgress)

#endif // LIBRARYTYPES_H
