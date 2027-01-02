#include "readingprogress.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>

ReadingProgress *ReadingProgress::instance()
{
    static ReadingProgress *s_instance = 0;
    if (!s_instance)
        s_instance = new ReadingProgress();
    return s_instance;
}

ReadingProgress::ReadingProgress(QObject *parent)
    : QObject(parent)
    , m_syncTimer(new QTimer(this))
{
    if (QCoreApplication::applicationName().isEmpty())
        QCoreApplication::setApplicationName(QStringLiteral("mangaviewer"));

    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataDir.isEmpty())
        dataDir = QDir::home().filePath(QStringLiteral(".local/share/mangaviewer"));
    QDir().mkpath(dataDir);
    m_storePath = QDir(dataDir).filePath(QStringLiteral("progress.json"));

    m_syncTimer->setSingleShot(true);
    m_syncTimer->setInterval(1000);
    connect(m_syncTimer, &QTimer::timeout, this, &ReadingProgress::sync);

    loadFromDisk();
}

QString ReadingProgress::storePath() const
{
    return m_storePath;
}

QString ReadingProgress::canonicalize(const QString &path) const
{
    if (path.isEmpty())
        return path;
    const QFileInfo info(path);
    if (info.exists()) {
        const QString canonical = info.canonicalFilePath();
        if (!canonical.isEmpty())
            return canonical;
    }
    return info.absoluteFilePath();
}

void ReadingProgress::loadFromDisk()
{
    m_chapters.clear();
    m_series.clear();

    QFile file(m_storePath);
    if (!file.exists())
        return;
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QByteArray bytes = file.readAll();
    file.close();

    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return;

    const QJsonObject root = doc.object();
    const QJsonObject seriesObj = root.value(QStringLiteral("series")).toObject();
    for (auto it = seriesObj.begin(); it != seriesObj.end(); ++it) {
        const QJsonObject entry = it.value().toObject();
        SeriesProgress sp;
        sp.seriesPath = it.key();
        sp.lastChapterPath = entry.value(QStringLiteral("lastChapter")).toString();
        sp.lastReadMs = static_cast<qint64>(entry.value(QStringLiteral("lastReadMs")).toDouble());
        m_series.insert(sp.seriesPath, sp);
    }

    const QJsonObject chaptersObj = root.value(QStringLiteral("chapters")).toObject();
    for (auto it = chaptersObj.begin(); it != chaptersObj.end(); ++it) {
        const QJsonObject entry = it.value().toObject();
        ChapterProgress cp;
        cp.chapterPath = it.key();
        cp.lastPage = entry.value(QStringLiteral("lastPage")).toInt(0);
        cp.pageCount = entry.value(QStringLiteral("pageCount")).toInt(0);
        cp.completed = entry.value(QStringLiteral("completed")).toBool(false);
        cp.lastReadMs = static_cast<qint64>(entry.value(QStringLiteral("lastReadMs")).toDouble());
        m_chapters.insert(cp.chapterPath, cp);
    }
}

void ReadingProgress::scheduleSync()
{
    m_syncTimer->start();
}

QString ReadingProgress::seriesPathForChapter(const QString &chapterPath) const
{
    for (auto it = m_series.constBegin(); it != m_series.constEnd(); ++it) {
        if (it.value().lastChapterPath == chapterPath)
            return it.key();
    }
    return QString();
}

ChapterProgress ReadingProgress::chapterProgress(const QString &chapterPath) const
{
    const QString key = canonicalize(chapterPath);
    if (m_chapters.contains(key))
        return m_chapters.value(key);

    // Also try the raw path in case the store was written before the path existed.
    if (!key.isEmpty() && m_chapters.contains(chapterPath))
        return m_chapters.value(chapterPath);

    ChapterProgress empty;
    empty.chapterPath = key.isEmpty() ? chapterPath : key;
    empty.lastPage = 0;
    empty.pageCount = 0;
    empty.completed = false;
    empty.lastReadMs = 0;
    return empty;
}

void ReadingProgress::setChapterProgress(const QString &chapterPath,
                                         int lastPage,
                                         int pageCount,
                                         bool completed)
{
    const QString key = canonicalize(chapterPath);
    if (key.isEmpty())
        return;

    ChapterProgress cp;
    cp.chapterPath = key;
    cp.lastPage = lastPage;
    cp.pageCount = pageCount;
    cp.completed = completed;
    cp.lastReadMs = QDateTime::currentMSecsSinceEpoch();
    m_chapters.insert(key, cp);

    const QString seriesPath = seriesPathForChapter(key);
    emit progressChanged(seriesPath, key);
    scheduleSync();
}

QString ReadingProgress::lastChapterForSeries(const QString &seriesPath) const
{
    const QString key = canonicalize(seriesPath);
    if (m_series.contains(key))
        return m_series.value(key).lastChapterPath;
    if (m_series.contains(seriesPath))
        return m_series.value(seriesPath).lastChapterPath;
    return QString();
}

void ReadingProgress::setLastChapterForSeries(const QString &seriesPath,
                                              const QString &chapterPath)
{
    const QString seriesKey = canonicalize(seriesPath);
    if (seriesKey.isEmpty())
        return;
    const QString chapterKey = canonicalize(chapterPath);

    SeriesProgress sp;
    sp.seriesPath = seriesKey;
    sp.lastChapterPath = chapterKey;
    sp.lastReadMs = QDateTime::currentMSecsSinceEpoch();
    m_series.insert(seriesKey, sp);

    emit progressChanged(seriesKey, chapterKey);
    scheduleSync();
}

ReadState ReadingProgress::readState(const QString &chapterPath) const
{
    const QString key = canonicalize(chapterPath);
    const bool hasRecord = m_chapters.contains(key)
            || (!key.isEmpty() && m_chapters.contains(chapterPath));
    if (!hasRecord)
        return ReadState::Unread;

    const ChapterProgress cp = m_chapters.contains(key)
            ? m_chapters.value(key)
            : m_chapters.value(chapterPath);

    if (cp.completed)
        return ReadState::Completed;

    if (cp.lastPage <= 0) {
        // InProgress if this chapter is the series last chapter.
        const QString lookup = cp.chapterPath.isEmpty() ? key : cp.chapterPath;
        if (!seriesPathForChapter(lookup).isEmpty())
            return ReadState::InProgress;
        return ReadState::Unread;
    }

    return ReadState::InProgress;
}

QList<SeriesProgress> ReadingProgress::recentlyReadSeries(int limit) const
{
    QList<SeriesProgress> list;
    for (auto it = m_series.constBegin(); it != m_series.constEnd(); ++it) {
        if (it.value().lastReadMs > 0)
            list.append(it.value());
    }

    std::sort(list.begin(), list.end(),
              [](const SeriesProgress &a, const SeriesProgress &b) {
                  return a.lastReadMs > b.lastReadMs;
              });

    if (limit < 0)
        limit = 0;
    if (list.size() > limit)
        list = list.mid(0, limit);
    return list;
}

void ReadingProgress::sync()
{
    m_syncTimer->stop();

    QDir().mkpath(QFileInfo(m_storePath).absolutePath());

    QJsonObject seriesObj;
    for (auto it = m_series.constBegin(); it != m_series.constEnd(); ++it) {
        QJsonObject entry;
        entry.insert(QStringLiteral("lastChapter"), it.value().lastChapterPath);
        entry.insert(QStringLiteral("lastReadMs"), static_cast<double>(it.value().lastReadMs));
        seriesObj.insert(it.key(), entry);
    }

    QJsonObject chaptersObj;
    for (auto it = m_chapters.constBegin(); it != m_chapters.constEnd(); ++it) {
        QJsonObject entry;
        entry.insert(QStringLiteral("lastPage"), it.value().lastPage);
        entry.insert(QStringLiteral("pageCount"), it.value().pageCount);
        entry.insert(QStringLiteral("completed"), it.value().completed);
        entry.insert(QStringLiteral("lastReadMs"), static_cast<double>(it.value().lastReadMs));
        chaptersObj.insert(it.key(), entry);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("series"), seriesObj);
    root.insert(QStringLiteral("chapters"), chaptersObj);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    const QString tempPath = m_storePath + QStringLiteral(".tmp");

    {
        QFile tempFile(tempPath);
        if (!tempFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return;
        if (tempFile.write(payload) != payload.size()) {
            tempFile.close();
            tempFile.remove();
            return;
        }
        tempFile.flush();
        tempFile.close();
    }

    // Atomic replace: remove destination then rename temp over it.
    if (QFile::exists(m_storePath))
        QFile::remove(m_storePath);
    if (!QFile::rename(tempPath, m_storePath)) {
        // Fallback copy if rename fails across filesystems.
        if (QFile::copy(tempPath, m_storePath))
            QFile::remove(tempPath);
    }
}
