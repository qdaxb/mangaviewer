#include "libraryscanner.h"

#include "seriesresolver.h"
#include "readingprogress.h"
#include "filemanager.h"
#include "zipfileloader.h"
#include "fex/fex.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaType>
#include <QtConcurrent>
#include <QSet>

namespace {
bool metaTypesRegistered = false;

void ensureMetaTypes()
{
    if (metaTypesRegistered)
        return;
    qRegisterMetaType<SeriesInfo>("SeriesInfo");
    qRegisterMetaType<ChapterInfo>("ChapterInfo");
    metaTypesRegistered = true;
}

int countArchiveImages(const QString &archivePath)
{
    // Use fex directly so a failed open cannot trip ZipFileLoader::close on
    // an uninitialized extractor pointer.
    fex_t *fex = NULL;
    const QByteArray pathBytes = QFile::encodeName(archivePath);
    const char *err = fex_open(&fex, pathBytes.constData());
    if (err != NULL || fex == NULL)
        return 0;
    int count = 0;
    while (!fex_done(fex)) {
        const char *name = fex_name(fex);
        if (name) {
            const QString suffix = QFileInfo(QString::fromUtf8(name)).suffix();
            if (FileManager::isSuffixAcceptable(suffix))
                ++count;
        }
        fex_next(fex);
    }
    fex_close(fex);
    return count;
}

int countFolderImages(const QString &dirPath)
{
    int count = 0;
    const QDir dir(dirPath);
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable);
    for (const QFileInfo &fileInfo : files) {
        if (FileManager::isSuffixAcceptable(fileInfo.suffix()))
            ++count;
    }
    return count;
}
}

LibraryScanner::LibraryScanner(QObject *parent)
    : QObject(parent)
    , m_generation(0)
    , m_scanning(0)
{
    ensureMetaTypes();
}

void LibraryScanner::setRoots(const QStringList &roots)
{
    m_roots = roots;
}

void LibraryScanner::scan()
{
    const int generation = m_generation.fetchAndAddRelaxed(1) + 1;
    m_scanning.storeRelaxed(1);
    const QStringList roots = m_roots;
    QtConcurrent::run([this, generation, roots]() {
        runScan(generation, roots);
    });
}

void LibraryScanner::cancel()
{
    m_generation.fetchAndAddRelaxed(1);
    m_scanning.storeRelaxed(0);
}

bool LibraryScanner::isScanning() const
{
    return m_scanning.loadRelaxed() != 0;
}

QString LibraryScanner::identityPath(const QString &path)
{
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    if (!canonical.isEmpty())
        return canonical;
    return info.absoluteFilePath();
}

SeriesInfo LibraryScanner::buildSeries(const QString &seriesPath,
                                       const QString &libraryRoot,
                                       const QList<ChapterInfo> &chapters) const
{
    SeriesInfo series;
    const QFileInfo info(seriesPath);
    series.path = identityPath(seriesPath);
    series.title = info.fileName();
    series.libraryRoot = identityPath(libraryRoot);
    series.chapters = chapters;
    series.coverChapterPath = chapters.isEmpty() ? QString() : chapters.first().path;
    series.lastChapterPath = ReadingProgress::instance()->lastChapterForSeries(series.path);
    series.completedCount = 0;
    series.inProgressCount = 0;
    for (const ChapterInfo &chapter : chapters) {
        const ReadState state = ReadingProgress::instance()->readState(chapter.path);
        if (state == ReadState::Completed)
            ++series.completedCount;
        else if (state == ReadState::InProgress)
            ++series.inProgressCount;
    }
    return series;
}

void LibraryScanner::runScan(int generation, QStringList roots)
{
    QSet<QString> seenSeries;
    auto stillCurrent = [this, generation]() {
        return m_generation.loadRelaxed() == generation;
    };

    for (const QString &rootRaw : roots) {
        if (!stillCurrent())
            break;

        const QFileInfo rootInfo(rootRaw);
        if (!rootInfo.exists()) {
            emit rootFailed(rootRaw, QStringLiteral("missing"));
            continue;
        }
        if (!rootInfo.isReadable()) {
            emit rootFailed(rootRaw, QStringLiteral("unreadable"));
            continue;
        }

        const QString root = identityPath(rootRaw);
        if (!rootInfo.isDir()) {
            emit rootFailed(rootRaw, QStringLiteral("not a directory"));
            continue;
        }

        QDir rootDir(root);
        const QFileInfoList children = rootDir.entryInfoList(
                    QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable,
                    QDir::Name);
        for (const QFileInfo &childInfo : children) {
            if (!stillCurrent())
                break;

            const QString childPath = identityPath(childInfo.absoluteFilePath());
            if (seenSeries.contains(childPath))
                continue;

            const PathKind kind = SeriesResolver::classify(childPath);
            if (kind == PathKind::LibraryContainer || kind == PathKind::Empty
                    || kind == PathKind::Missing) {
                continue;
            }

            QList<ChapterInfo> chapters;
            if (kind == PathKind::Chapter) {
                ChapterInfo chapter;
                chapter.path = childPath;
                chapter.title = childInfo.fileName();
                if (childInfo.isFile() && ZipFileLoader::isZipFile(childInfo.suffix())) {
                    chapter.kind = ChapterKind::Archive;
                    chapter.pageCount = countArchiveImages(childPath);
                } else {
                    chapter.kind = ChapterKind::Folder;
                    chapter.pageCount = countFolderImages(childPath);
                }
                chapters.append(chapter);
            } else if (kind == PathKind::Series) {
                chapters = SeriesResolver::listChapters(childPath);
                if (chapters.isEmpty())
                    continue;
            } else {
                continue;
            }

            const SeriesInfo series = buildSeries(childPath, root, chapters);
            if (!stillCurrent())
                break;
            if (seenSeries.contains(series.path))
                continue;
            seenSeries.insert(series.path);
            emit seriesFound(series);
        }
    }

    if (stillCurrent()) {
        m_scanning.storeRelaxed(0);
        emit scanFinished();
    }
}
