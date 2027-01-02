#ifndef QGRAPHICSMANAGAVIEW_H
#define QGRAPHICSMANAGAVIEW_H

#include <QWidget>
#include <QGraphicsScene>
#include "common.h"
#include <QQueue>
#include "filemanager.h"
#include <QSettings>
#include <QPoint>
#include "pagemanager.h"
#include "qgraphicsgridscrollitem.h"
#include "settingsdialog.h"
class QGraphicsPagedPixmapItem;
class QGraphicsTextItem;
class ShortcutManager;
class LibraryWindow;
class QTimer;

namespace Ui {
class QGraphicsManagaView;
}
class QInputEvent;
class QGraphicsManagaView : public QWidget
{
    Q_OBJECT
    
public:
    explicit QGraphicsManagaView(QWidget *parent = 0);
    ~QGraphicsManagaView();
    QString currentPath();
    void go(qreal step=-1);
    void back(qreal step=-1);
    void nextPage();
    void perviousPage();
    void nextChapter();
    void previousChapter();
    int gotoPage(int page);
    void dropEvent(QDropEvent *event);
    void dragEnterEvent(QDragEnterEvent *);
    void resizeEvent(QResizeEvent *event);
    void keyReleaseEvent(QKeyEvent *);
    void keyPressEvent(QKeyEvent *event);
    int load(QString fileorpath);
    void mouseMoveEvent(QMouseEvent *);
    void mouseReleaseEvent(QMouseEvent *);
    void mousePressEvent(QMouseEvent *);
    void setScale(qreal rate);
    void wheelEvent(QWheelEvent *);
    qreal getScale();
    void closeEvent(QCloseEvent *event);
    void updateTitle();
    void leaveEvent(QEvent *event);
    void enterEvent(QEvent *event);
    void showMsg(QString msg, int timeInSecond=3);
    void timerEvent(QTimerEvent *event);
    void toggleProgressBar();
    void toggleHelpMessage(bool hide=false);
    void toggleSplitPage();
    void toggleTransformMode();
    void fitImage();
    void hideMsg();
    bool eventFilter(QObject *obj, QEvent *event);
    int gotoDialog();
    void openLibrary();
    void toggleLibrary();
    int openChapter(const QString &chapterPath, int page = 0);
    bool hasLoadedChapter() const;
private:
    void init(int index=0);
    void updateLayout();
    void adjustPages();
    QString modCMD(QInputEvent *event);
    void updateReadingProgress(bool forceSync=false);
    void scheduleProgressSave();
    void writeLastRead(const QString &chapterPath, int fileIndex);
    bool isMangaFolderRoot(const QString &path) const;
    Ui::QGraphicsManagaView *ui;
    QGraphicsScene scene;
    QQueue<QGraphicsPagedPixmapItem*> pageViewers;
    QQueue<int> pageIndexs;
    FileManager fileManager;
    PageManager *pageManager;
    QGraphicsGridScrollItem *scrollItem;
    bool isLastPage;
    bool isFirstPage;
    int moveStep;
    qreal rate;
    QSettings setting;
    QPoint dragPosition;
    bool leftAndRightButton;
    bool leftDblClick;
    void updateProgressBar();
    bool altKey;
    QGraphicsSimpleTextItem *msgItem;
    QPoint lastPos;
    QList<int> msgtimer;
    int mouseDblClickTimer;
    qreal backgroundOpacity;
    qreal foregroundOpacity;
    QKeySequence getKeySequence(QKeyEvent *event);
    ShortcutManager *shortcutManager;
    int progressBarHeight;
    int moveDelta;
    qreal moveRate;
    SettingsDialog *settingsDialog;
    QGraphicsTextItem *helpMessageItem;
    QSize savedSize;
    void showSplitMsg();
    QString transformationMode;
    LibraryWindow *libraryWindow;
    bool m_hasLoadedChapter;
    QTimer *progressSaveTimer;
private slots:
    void onLoadImage(int index);
    void onUnloadImage(int index);
    void registerGlobalShortcutFailed(QKeySequence& seq);
    void openSettings();
    void applyDisplaySettings();
    void onChapterActivated(const QString &chapterPath, int page);
    void onLibraryClosed();
    void onLibraryRootsChanged(const QStringList &roots);
    void onProgressSaveTimeout();
};

#endif // QGRAPHICSMANAGAVIEW_H
