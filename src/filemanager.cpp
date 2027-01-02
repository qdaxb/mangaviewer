#include "filemanager.h"
#include <QString>
#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QCollator>
#include <QStack>
#include <QList>
#include <QDebug>
#include <algorithm>
#include "zipfileloader.h"
#include "localfolderloader.h"
#include "common.h"
#include "seriesresolver.h"
FileManager::FileManager()
{
    fileListInCurrentFolder=new QStringList();
    folderStack=new QStack<FolderLoader*>();
    currentFolderLoader=NULL;
}

namespace {
bool directoryHasAcceptableImages(const QDir &dir)
{
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable);
    for (const QFileInfo &fileInfo : files) {
        if (FileManager::isSuffixAcceptable(fileInfo.suffix()))
            return true;
    }
    return false;
}

QString normalizedPath(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists())
        return info.absoluteFilePath();
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}

QStringList siblingChapterPaths(const QString &current)
{
    QStringList chapters;
    if (current.isEmpty())
        return chapters;

    const QFileInfo currentInfo(current);
    const QDir parentDir = currentInfo.absoluteDir();
    if (!parentDir.exists())
        return chapters;

    const QFileInfoList dirs = parentDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &dirInfo : dirs) {
        const QDir siblingDir(dirInfo.absoluteFilePath());
        if (!directoryHasAcceptableImages(siblingDir))
            continue;
        chapters.append(dirInfo.absoluteFilePath());
    }

    const QFileInfoList files = parentDir.entryInfoList(QDir::Files);
    for (const QFileInfo &fileInfo : files) {
        if (ZipFileLoader::isZipFile(fileInfo.suffix()))
            chapters.append(fileInfo.absoluteFilePath());
    }

    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(chapters.begin(), chapters.end(),
              [&collator](const QString &a, const QString &b) {
                  return collator.compare(a, b) < 0;
              });
    return chapters;
}

QStringList pathsFromSeriesRoot(const QString &root)
{
    QStringList chapters;
    const QList<ChapterInfo> infos = SeriesResolver::listChapters(root);
    for (const ChapterInfo &info : infos)
        chapters.append(info.path);
    return chapters;
}
}

QString FileManager::seriesRoot() const
{
    return m_seriesRoot;
}

void FileManager::setSeriesRoot(const QString &seriesPath)
{
    if (seriesPath.isEmpty()) {
        m_seriesRoot.clear();
        return;
    }
    m_seriesRoot = normalizedPath(seriesPath);
}

QStringList FileManager::chapterPaths() const
{
    if (!m_seriesRoot.isEmpty())
        return pathsFromSeriesRoot(m_seriesRoot);

    if (currentFolderLoader == NULL)
        return QStringList();

    const QString current = currentFolderLoader->path();
    if (current.isEmpty())
        return QStringList();

    const QString inferred = SeriesResolver::seriesRootForChapter(current);
    if (!inferred.isEmpty())
        return pathsFromSeriesRoot(inferred);

    return siblingChapterPaths(current);
}

QString FileManager::nextChapterPath() const
{
    const QStringList chapters = chapterPaths();
    if (chapters.isEmpty() || currentFolderLoader == NULL)
        return QString();

    const QFileInfo currentInfo(currentFolderLoader->path());
    const QString currentAbsolute = currentInfo.canonicalFilePath().isEmpty()
            ? currentInfo.absoluteFilePath()
            : currentInfo.canonicalFilePath();

    int index = -1;
    for (int i = 0; i < chapters.size(); ++i) {
        const QFileInfo siblingInfo(chapters.at(i));
        const QString siblingAbsolute = siblingInfo.canonicalFilePath().isEmpty()
                ? siblingInfo.absoluteFilePath()
                : siblingInfo.canonicalFilePath();
        if (siblingAbsolute == currentAbsolute) {
            index = i;
            break;
        }
    }

    if (index < 0 || index >= chapters.size() - 1)
        return QString();
    return chapters.at(index + 1);
}

QString FileManager::previousChapterPath() const
{
    const QStringList chapters = chapterPaths();
    if (chapters.isEmpty() || currentFolderLoader == NULL)
        return QString();

    const QFileInfo currentInfo(currentFolderLoader->path());
    const QString currentAbsolute = currentInfo.canonicalFilePath().isEmpty()
            ? currentInfo.absoluteFilePath()
            : currentInfo.canonicalFilePath();

    int index = -1;
    for (int i = 0; i < chapters.size(); ++i) {
        const QFileInfo siblingInfo(chapters.at(i));
        const QString siblingAbsolute = siblingInfo.canonicalFilePath().isEmpty()
                ? siblingInfo.absoluteFilePath()
                : siblingInfo.canonicalFilePath();
        if (siblingAbsolute == currentAbsolute) {
            index = i;
            break;
        }
    }

    if (index <= 0)
        return QString();
    return chapters.at(index - 1);
}

QString FileManager::nextFolder()
{
    return nextChapterPath();
}

QString FileManager::previousFolder()
{
    return previousChapterPath();
}

int FileManager::load(QString fileorpath)
{

    //容器初始化

    QFileInfo fileInfo(fileorpath);
    if(!fileInfo.exists())
        return -1;
    if(currentFolderLoader!=NULL)
    {
        delete currentFolderLoader;
        currentFolderLoader=NULL;
    }
    if(fileInfo.isDir())
        return loadFromFolder(fileorpath);
    else
    {
        QString ext=fileInfo.suffix();
        if(ZipFileLoader::isZipFile(ext))
        {
            return loadFromZipFile(fileorpath);
        }
        else
        {
            QString folder=fileInfo.absolutePath();
            QFileInfo folderInfo(folder);
            QString ext=folderInfo.suffix();
            if(folderInfo.isDir())
            {
                return loadFromFolder(folder);
            }
            else if(ZipFileLoader::isZipFile(ext))
            {
                return loadFromZipFile(fileorpath);
            }

        }
    }
    return -1;

}
int FileManager::loadFromZipFile(QString path)
{
    currentFolderLoader=new ZipFileLoader(path);
    int rtn=currentFolderLoader->open();
    if(rtn==-1)
        return -1;
    folderStack->push(currentFolderLoader);
    fileListInCurrentFolder->clear();
    QStringList files=currentFolderLoader->fileList();
    std::sort(files.begin(),files.end(),fileNameLessThan);
    for(int i=0;i<files.size();i++)
    {
        if(isSuffixAcceptable( files.at(i).split('.').last()))
        fileListInCurrentFolder->append(files.at(i));
    }
    return 0;
}

int FileManager::loadFromFolder(QString path)
{
    currentFolderLoader=new LocalFolderLoader(path);
    this->folderStack->push(currentFolderLoader);
    this->fileListInCurrentFolder->clear();
    QStringList files=currentFolderLoader->fileList();
    std::sort(files.begin(),files.end(),fileNameLessThan);
    for(int i=0;i<files.size();i++)
    {
        if(isSuffixAcceptable( files.at(i).split('.').last()))
        fileListInCurrentFolder->append(files.at(i));
    }

    return 0;
}



QList<QString> &FileManager::list()
{
    return *fileListInCurrentFolder;
}

int FileManager::size()
{
    return fileListInCurrentFolder->size();
}

bool FileManager::hasNext()
{
    return true;
}

bool FileManager::hasPrevious()
{
    return true;
}

QString FileManager::currentFolder()
{
    if(currentFolderLoader==NULL)
        return "";
    return currentFolderLoader->path();
}
QString FileManager::get(int index)
{
    if(fileListInCurrentFolder->size()-1==index)
        return "";
    return fileListInCurrentFolder->at(index);
}
QByteArray FileManager::loadData(int index)
{
    if(currentFolderLoader==NULL || fileListInCurrentFolder==NULL)
        return QByteArray();
    if(index<0 || index>=fileListInCurrentFolder->size())
        return QByteArray();
    return currentFolderLoader->loadFile(fileListInCurrentFolder->at(index));
}


int FileManager::get(QString fileName)
{

    return fileListInCurrentFolder->indexOf(fileName);
}

bool FileManager::isSuffixAcceptable(QString suffix)
{
    QString lowersuffix=suffix.toLower();
    return (lowersuffix=="jpeg"||lowersuffix=="jpg"||lowersuffix=="png"||lowersuffix=="bmp"||lowersuffix=="webp");
}

int FileManager::indexOf(QString filePath)
{
    return fileListInCurrentFolder->indexOf(filePath);
}
