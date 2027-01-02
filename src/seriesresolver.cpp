#include "seriesresolver.h"

#include "filemanager.h"
#include "zipfileloader.h"
#include "common.h"
#include "fex/fex.h"

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <algorithm>
#include <string>

namespace {

QString normalizedPath(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists())
        return info.absoluteFilePath();
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}

int countFolderImages(const QString &dirPath)
{
    const QDir dir(dirPath);
    if (!dir.exists())
        return 0;
    int count = 0;
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable);
    for (const QFileInfo &fileInfo : files) {
        if (FileManager::isSuffixAcceptable(fileInfo.suffix()))
            ++count;
    }
    return count;
}

int countArchiveImages(const QString &archivePath)
{
    // Use fex directly: ZipFileLoader::close() calls fex_close even when
    // open() failed (uninitialized fex), which can crash.
    fex_t *fex = nullptr;
    const char *err = fex_open(&fex, archivePath.toStdString().c_str());
    if (err != nullptr || fex == nullptr)
        return 0;

    int count = 0;
    while (!fex_done(fex)) {
        const char *name = fex_name(fex);
        if (name) {
            const QString qname = QString::fromLatin1(name);
            const QString suffix = qname.section(QLatin1Char('.'), -1);
            if (FileManager::isSuffixAcceptable(suffix))
                ++count;
        }
        fex_next(fex);
    }
    fex_close(fex);
    return count;
}

bool directoryHasArchives(const QDir &dir)
{
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable);
    for (const QFileInfo &fileInfo : files) {
        if (ZipFileLoader::isZipFile(fileInfo.suffix()))
            return true;
    }
    return false;
}

ChapterInfo makeFolderChapter(const QString &path)
{
    ChapterInfo info;
    info.path = normalizedPath(path);
    info.title = QFileInfo(info.path).fileName();
    info.kind = ChapterKind::Folder;
    info.pageCount = countFolderImages(info.path);
    return info;
}

ChapterInfo makeArchiveChapter(const QString &path)
{
    ChapterInfo info;
    info.path = normalizedPath(path);
    info.title = QFileInfo(info.path).fileName();
    info.kind = ChapterKind::Archive;
    info.pageCount = countArchiveImages(info.path);
    return info;
}

void appendDirectChapters(const QDir &dir, QList<ChapterInfo> *out)
{
    const QFileInfoList dirs = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable);
    for (const QFileInfo &dirInfo : dirs) {
        if (SeriesResolver::folderHasImages(dirInfo.absoluteFilePath()))
            out->append(makeFolderChapter(dirInfo.absoluteFilePath()));
    }

    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable);
    for (const QFileInfo &fileInfo : files) {
        if (!ZipFileLoader::isZipFile(fileInfo.suffix()))
            continue;
        ChapterInfo chapter = makeArchiveChapter(fileInfo.absoluteFilePath());
        // Omit archives with no readable images (empty.cbz may be omitted).
        if (chapter.pageCount <= 0)
            continue;
        out->append(chapter);
    }
}

bool hasImmediateChapters(const QString &dirPath)
{
    const QDir dir(dirPath);
    if (!dir.exists())
        return false;
    if (SeriesResolver::folderHasImages(dirPath))
        return true;
    QList<ChapterInfo> direct;
    appendDirectChapters(dir, &direct);
    return !direct.isEmpty();
}

// True when child is a volume-style folder: no images/archives here, but
// direct chapter folders/archives one level down (Series/Volume/Chapter).
bool isVolumeLikeDir(const QString &dirPath)
{
    if (SeriesResolver::folderHasImages(dirPath))
        return false;
    const QDir dir(dirPath);
    if (directoryHasArchives(dir))
        return false;
    return hasImmediateChapters(dirPath);
}

} // namespace

bool SeriesResolver::folderHasImages(const QString &dirPath)
{
    const QDir dir(dirPath);
    if (!dir.exists())
        return false;
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable);
    for (const QFileInfo &fileInfo : files) {
        if (FileManager::isSuffixAcceptable(fileInfo.suffix()))
            return true;
    }
    return false;
}

QList<ChapterInfo> SeriesResolver::listChapters(const QString &seriesRoot)
{
    QList<ChapterInfo> chapters;
    const QFileInfo rootInfo(seriesRoot);
    if (!rootInfo.exists() || !rootInfo.isDir())
        return chapters;

    const QString rootPath = normalizedPath(seriesRoot);
    if (folderHasImages(rootPath)) {
        chapters.append(makeFolderChapter(rootPath));
        return chapters;
    }

    const QDir rootDir(rootPath);
    const QFileInfoList children = rootDir.entryInfoList(
                QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable);

    // Pre-pass: if any child directory looks like a full series (has its own
    // archives, or is not purely volume-like while another child is a series),
    // then nested series-like children are ignored for chapter listing.
    // Volume hosts (Nested Series) only have volume-like children and nest.
    bool hasArchiveBearingChild = false;
    bool hasNonVolumeSeriesChild = false;
    for (const QFileInfo &child : children) {
        if (!child.isDir())
            continue;
        const QString childPath = child.absoluteFilePath();
        if (folderHasImages(childPath))
            continue;
        const QDir childDir(childPath);
        if (directoryHasArchives(childDir)) {
            hasArchiveBearingChild = true;
            hasNonVolumeSeriesChild = true;
            continue;
        }
        // Deep series (e.g. Nested Series under a library): volume-like children
        // under this child mean it is series-like, not a volume itself.
        if (!hasImmediateChapters(childPath)) {
            const QFileInfoList grandDirs = childDir.entryInfoList(
                        QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable);
            for (const QFileInfo &grand : grandDirs) {
                if (isVolumeLikeDir(grand.absoluteFilePath())) {
                    hasNonVolumeSeriesChild = true;
                    break;
                }
            }
        }
    }
    const bool ignoreSeriesLikeNesting =
            hasArchiveBearingChild || hasNonVolumeSeriesChild;

    for (const QFileInfo &child : children) {
        if (child.isFile()) {
            if (!ZipFileLoader::isZipFile(child.suffix()))
                continue;
            ChapterInfo chapter = makeArchiveChapter(child.absoluteFilePath());
            if (chapter.pageCount <= 0)
                continue;
            chapters.append(chapter);
            continue;
        }

        if (!child.isDir())
            continue;

        const QString childPath = child.absoluteFilePath();
        if (folderHasImages(childPath)) {
            chapters.append(makeFolderChapter(childPath));
            continue;
        }

        const QDir childDir(childPath);
        if (directoryHasArchives(childDir)) {
            // Child has archives of its own: not a chapter folder; do not nest
            // (brief: nest only when child has no images and no archives).
            continue;
        }

        // Nested one extra level: Series/Volume/Chapter.
        // Skip nesting into series-like children when this root looks like a
        // library container (has archive-bearing or deep series siblings).
        if (ignoreSeriesLikeNesting)
            continue;

        appendDirectChapters(childDir, &chapters);
    }

    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(chapters.begin(), chapters.end(),
              [&collator, &rootPath](const ChapterInfo &a, const ChapterInfo &b) {
                  const QString relA = QDir(rootPath).relativeFilePath(a.path);
                  const QString relB = QDir(rootPath).relativeFilePath(b.path);
                  return collator.compare(relA, relB) < 0;
              });
    return chapters;
}

PathKind SeriesResolver::classify(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isReadable())
        return PathKind::Missing;

    if (info.isFile()) {
        if (ZipFileLoader::isZipFile(info.suffix()))
            return PathKind::Chapter;
        if (FileManager::isSuffixAcceptable(info.suffix()))
            return PathKind::Chapter;
        return PathKind::Empty;
    }

    if (!info.isDir())
        return PathKind::Missing;

    const QString dirPath = normalizedPath(path);
    if (folderHasImages(dirPath))
        return PathKind::Chapter;

    const QList<ChapterInfo> chapters = listChapters(dirPath);

    bool hasSeriesChild = false;
    const QDir dir(dirPath);
    const QFileInfoList childDirs = dir.entryInfoList(
                QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable);
    for (const QFileInfo &childInfo : childDirs) {
        const QString childPath = childInfo.absoluteFilePath();
        if (folderHasImages(childPath))
            continue;
        // A series child has a non-empty chapter list (volumes or flat series).
        if (!listChapters(childPath).isEmpty()) {
            hasSeriesChild = true;
            break;
        }
    }

    if (!chapters.isEmpty())
        return PathKind::Series;
    if (hasSeriesChild)
        return PathKind::LibraryContainer;
    return PathKind::Empty;
}

QString SeriesResolver::resolveOpenPath(const QString &path,
                                        const QString &lastChapterHint)
{
    const QFileInfo info(path);
    if (!info.exists())
        return QString();

    // Image file: return parent folder (existing FileManager behavior).
    if (info.isFile() && FileManager::isSuffixAcceptable(info.suffix()))
        return normalizedPath(info.absolutePath());

    const PathKind kind = classify(path);
    if (kind == PathKind::Chapter)
        return normalizedPath(path);

    if (kind == PathKind::Series) {
        const QList<ChapterInfo> chapters = listChapters(path);
        if (chapters.isEmpty())
            return QString();

        if (!lastChapterHint.isEmpty()) {
            const QString hintNorm = normalizedPath(lastChapterHint);
            for (const ChapterInfo &chapter : chapters) {
                if (normalizedPath(chapter.path) == hintNorm
                        && QFileInfo(chapter.path).exists()) {
                    return chapter.path;
                }
            }
        }
        return chapters.first().path;
    }

    return QString();
}

QString SeriesResolver::seriesRootForChapter(const QString &chapterPath)
{
    const QFileInfo chapterInfo(chapterPath);
    if (!chapterInfo.exists())
        return QString();

    // Parent directory of the chapter folder or archive file.
    const QFileInfo parentInfo(chapterInfo.absolutePath());
    if (!parentInfo.exists() || !parentInfo.isDir())
        return QString();

    const QString parent = normalizedPath(parentInfo.absoluteFilePath());

    // Nested volume case: Series/Volume/ch — prefer grandparent Series when
    // the parent folder has no images of its own.
    if (!folderHasImages(parent)) {
        const QFileInfo grandInfo(QFileInfo(parent).absolutePath());
        if (grandInfo.exists() && grandInfo.isDir()) {
            const QString grandparent = normalizedPath(grandInfo.absoluteFilePath());
            if (classify(grandparent) == PathKind::Series)
                return grandparent;
        }
    }

    const PathKind parentKind = classify(parent);
    if (parentKind == PathKind::Series)
        return parent;
    return QString();
}

QString SeriesResolver::firstImagePath(const QString &chapterPath)
{
    const QFileInfo info(chapterPath);
    if (!info.exists())
        return QString();

    if (info.isFile()) {
        // Archive chapter: thumbnail code opens the archive itself.
        if (ZipFileLoader::isZipFile(info.suffix()))
            return QString();
        return QString();
    }

    if (!info.isDir())
        return QString();

    const QDir dir(normalizedPath(chapterPath));
    QStringList names;
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable);
    for (const QFileInfo &fileInfo : files) {
        if (FileManager::isSuffixAcceptable(fileInfo.suffix()))
            names.append(fileInfo.fileName());
    }
    if (names.isEmpty())
        return QString();

    std::sort(names.begin(), names.end(), fileNameLessThan);
    return dir.absoluteFilePath(names.first());
}
