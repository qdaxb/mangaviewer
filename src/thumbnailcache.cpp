#include "thumbnailcache.h"

#include "seriesresolver.h"
#include "filemanager.h"
#include "zipfileloader.h"
#include "common.h"
#include "fex/fex.h"

#include <QCryptographicHash>
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QStandardPaths>
#include <QThread>
#include <QThreadPool>
#include <QtConcurrent>
#include <algorithm>

namespace {
const int kThumbWidth = 160;
const int kThumbHeight = 220;
const int kMemoryBudgetBytes = 32 * 1024 * 1024;
}

ThumbnailCache::ThumbnailCache(QObject *parent)
    : QObject(parent)
    , m_memory(kMemoryBudgetBytes)
{
    QThreadPool::globalInstance()->setMaxThreadCount(
                qMin(4, QThread::idealThreadCount()));
}

ThumbnailCache *ThumbnailCache::instance()
{
    static ThumbnailCache cache;
    return &cache;
}

QString ThumbnailCache::identityPath(const QString &path)
{
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    if (!canonical.isEmpty())
        return canonical;
    return info.absoluteFilePath();
}

QPixmap ThumbnailCache::makePlaceholder(const QSize &size) const
{
    QSize target = size.isValid() && size.width() > 0 && size.height() > 0
            ? size
            : QSize(kThumbWidth, kThumbHeight);
    QPixmap pixmap(target);
    pixmap.fill(QColor(QStringLiteral("#343a4a")));
    return pixmap;
}

QPixmap ThumbnailCache::placeholder(const QSize &size) const
{
    return makePlaceholder(size);
}

QPixmap ThumbnailCache::cached(const QString &seriesPath) const
{
    QMutexLocker locker(&m_mutex);
    QPixmap *pix = m_memory.object(identityPath(seriesPath));
    if (!pix)
        return QPixmap();
    return *pix;
}

QString ThumbnailCache::cacheFilePath(const QString &coverChapterPath) const
{
    const QFileInfo info(coverChapterPath);
    const QString canonical = identityPath(coverChapterPath);
    const QString mtime = QString::number(
                info.lastModified().toMSecsSinceEpoch());
    const QString size = QString::number(info.size());
    const QByteArray key = QCryptographicHash::hash(
                (canonical + QLatin1Char('|') + mtime + QLatin1Char('|') + size).toUtf8(),
                QCryptographicHash::Sha1).toHex();

    const QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + QStringLiteral("/thumbnails/");
    QDir().mkpath(base);
    return base + QString::fromLatin1(key) + QStringLiteral(".jpg");
}

QImage ThumbnailCache::scaleAndCrop(const QImage &source) const
{
    if (source.isNull())
        return QImage();

    const QImage scaled = source.scaled(kThumbWidth, kThumbHeight,
                                        Qt::KeepAspectRatioByExpanding,
                                        Qt::SmoothTransformation);
    const int x = qMax(0, (scaled.width() - kThumbWidth) / 2);
    const int y = qMax(0, (scaled.height() - kThumbHeight) / 2);
    return scaled.copy(x, y, kThumbWidth, kThumbHeight);
}

QImage ThumbnailCache::loadCoverImage(const QString &coverChapterPath) const
{
    const QFileInfo info(coverChapterPath);
    if (!info.exists())
        return QImage();

    if (info.isFile() && ZipFileLoader::isZipFile(info.suffix())) {
        fex_t *fex = NULL;
        const QByteArray pathBytes = QFile::encodeName(coverChapterPath);
        const char *err = fex_open(&fex, pathBytes.constData());
        if (err != NULL || fex == NULL)
            return QImage();

        QStringList names;
        while (!fex_done(fex)) {
            const char *name = fex_name(fex);
            if (name)
                names.append(QString::fromUtf8(name));
            fex_next(fex);
        }
        std::sort(names.begin(), names.end(), fileNameLessThan);

        QImage image;
        for (const QString &name : names) {
            if (!FileManager::isSuffixAcceptable(QFileInfo(name).suffix()))
                continue;
            fex_rewind(fex);
            bool found = false;
            while (!fex_done(fex)) {
                const char *cur = fex_name(fex);
                if (cur && QString::fromUtf8(cur) == name) {
                    found = true;
                    break;
                }
                fex_next(fex);
            }
            if (!found)
                continue;
            const void *out = NULL;
            if (fex_data(fex, &out) != NULL || out == NULL)
                continue;
            const QByteArray data(static_cast<const char *>(out), fex_size(fex));
            if (image.loadFromData(data))
                break;
        }
        fex_close(fex);
        return image;
    }

    const QString imagePath = SeriesResolver::firstImagePath(coverChapterPath);
    if (imagePath.isEmpty())
        return QImage();
    QImage image;
    if (!image.load(imagePath))
        return QImage();
    return image;
}

void ThumbnailCache::storeAndEmit(const QString &seriesPath, const QPixmap &pixmap)
{
    {
        QMutexLocker locker(&m_mutex);
        m_inflight.remove(seriesPath);
        if (!pixmap.isNull()) {
            const int cost = qMax(1, pixmap.width() * pixmap.height() * 4);
            m_memory.insert(seriesPath, new QPixmap(pixmap), cost);
        }
    }
    emit thumbnailReady(seriesPath, pixmap);
}

void ThumbnailCache::deliverPixmap(const QString &seriesPath, const QPixmap &pixmap)
{
    storeAndEmit(seriesPath, pixmap);
}

void ThumbnailCache::deliverImage(const QString &seriesPath, const QImage &image)
{
    QPixmap pixmap;
    if (!image.isNull())
        pixmap = QPixmap::fromImage(image);
    else
        pixmap = makePlaceholder(QSize(kThumbWidth, kThumbHeight));
    storeAndEmit(seriesPath, pixmap);
}

void ThumbnailCache::processRequest(const QString &seriesPath,
                                    const QString &coverChapterPath)
{
    QImage result;

    const QString diskPath = cacheFilePath(coverChapterPath);
    if (QFile::exists(diskPath)) {
        QImage fromDisk;
        if (fromDisk.load(diskPath))
            result = fromDisk;
    }

    if (result.isNull()) {
        const QImage cover = scaleAndCrop(loadCoverImage(coverChapterPath));
        if (!cover.isNull()) {
            cover.save(diskPath, "JPG", 85);
            result = cover;
        }
    }

    // Convert to QPixmap on the GUI thread.
    QMetaObject::invokeMethod(this, "deliverImage", Qt::QueuedConnection,
                              Q_ARG(QString, seriesPath),
                              Q_ARG(QImage, result));
}

void ThumbnailCache::request(const QString &seriesPath,
                             const QString &coverChapterPath)
{
    const QString key = identityPath(seriesPath);
    {
        QMutexLocker locker(&m_mutex);
        QPixmap *existing = m_memory.object(key);
        if (existing && !existing->isNull()) {
            const QPixmap copy = *existing;
            locker.unlock();
            QMetaObject::invokeMethod(this, "deliverPixmap", Qt::QueuedConnection,
                                      Q_ARG(QString, key),
                                      Q_ARG(QPixmap, copy));
            return;
        }
        if (m_inflight.contains(key))
            return;
        m_inflight.insert(key);
    }

    const QString cover = coverChapterPath;
    QtConcurrent::run([this, key, cover]() {
        processRequest(key, cover);
    });
}
