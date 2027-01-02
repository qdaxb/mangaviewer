#ifndef THUMBNAILCACHE_H
#define THUMBNAILCACHE_H

#include <QObject>
#include <QPixmap>
#include <QSize>
#include <QString>
#include <QCache>
#include <QMutex>
#include <QSet>
#include <QImage>

class ThumbnailCache : public QObject
{
    Q_OBJECT
public:
    static ThumbnailCache *instance();
    QPixmap placeholder(const QSize &size) const;
    void request(const QString &seriesPath, const QString &coverChapterPath);
    QPixmap cached(const QString &seriesPath) const;

signals:
    void thumbnailReady(const QString &seriesPath, const QPixmap &pixmap);

private slots:
    void deliverImage(const QString &seriesPath, const QImage &image);
    void deliverPixmap(const QString &seriesPath, const QPixmap &pixmap);

private:
    explicit ThumbnailCache(QObject *parent = 0);
    void processRequest(const QString &seriesPath, const QString &coverChapterPath);
    QImage loadCoverImage(const QString &coverChapterPath) const;
    QImage scaleAndCrop(const QImage &source) const;
    QString cacheFilePath(const QString &coverChapterPath) const;
    QPixmap makePlaceholder(const QSize &size) const;
    void storeAndEmit(const QString &seriesPath, const QPixmap &pixmap);
    static QString identityPath(const QString &path);

    mutable QMutex m_mutex;
    QCache<QString, QPixmap> m_memory;
    QSet<QString> m_inflight;
};

#endif // THUMBNAILCACHE_H
