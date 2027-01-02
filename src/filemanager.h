#ifndef FILEMANAGER_H
#define FILEMANAGER_H

#include <QString>
#include <folderloader.h>
template<class T>
class QStack;
template<class T>
class QList;
#include <QStringList>
class FileManager
{
public:
    FileManager();
    virtual QString currentFolder();
    virtual QString nextFolder();
    virtual QString previousFolder();
    QStringList chapterPaths() const;
    QString nextChapterPath() const;
    QString previousChapterPath() const;
    QString seriesRoot() const;
    void setSeriesRoot(const QString &seriesPath);
    virtual int load(QString fileorpath);
    virtual QList<QString> &list();
    virtual int size();
    virtual bool hasNext();
    virtual bool hasPrevious();
    QString get(int index);
    int get(QString fileName);
    QByteArray loadData(int index);
    static bool isSuffixAcceptable(QString suffix);
    int indexOf(QString filePath);
private:
    QStringList *fileListInCurrentFolder;
    QStack<FolderLoader*>* folderStack;
    int loadFromFolder(QString fileorpath);
    int loadFromZipFile(QString path);
    QString currentFile;
    FolderLoader *currentFolderLoader;
    QString m_seriesRoot;
};

#endif // FILEMANAGER_H
