#include <QGraphicsScene>
#include <QBrush>
#include <QDebug>
#include <QPixmap>
#include <QKeyEvent>
#include <QSettings>
#include <QApplication>
#include <algorithm>
#include <QUrl>
#include <QFileInfo>
#include "filemanager.h"
#include "viewercommand.h"
#include "qgraphicsmanagaview.h"
#include "ui_qgraphicsmanagaview.h"
#include "qgraphicspagedpixmapitem.h"
#include "zipfileloader.h"
#include <QMimeData>
#include <QWidget>
#include <QDialog>
#include <QTextCodec>
#include "qgraphicssimplebackgroundtextitem.h"
#include "shortcutmanager.h"
#include <QGraphicsTextItem>
#include <QSpinBox>
#include "gotodialog.h"
#include <QDesktopWidget>
#include <QDir>
#include <QTimer>
#include "seriesresolver.h"
#include "readingprogress.h"
#include "librarywindow.h"
QGraphicsManagaView::QGraphicsManagaView(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::QGraphicsManagaView),scene(),pageViewers(),pageIndexs(),fileManager(),rate(1),
    setting(runtimeConfigFile(QStringLiteral("settings.ini")),QSettings::IniFormat),
    libraryWindow(0),
    m_hasLoadedChapter(false),
    progressSaveTimer(0)
{
    ui->setupUi(this);
    ui->graphicsView->setScene(&scene);
    ui->graphicsView->setAcceptDrops(false);
    ui->graphicsView->setMouseTracking(true);
    ui->graphicsView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->graphicsView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMouseTracking(true);
    this->setAcceptDrops(true);
    setStyleSheet("background-color:transparent;");
    setAttribute(Qt::WA_TranslucentBackground,true);
    progressBarHeight=3;
    helpMessageItem=NULL;
    scene.setBackgroundBrush(QBrush(Qt::black));
    pageManager=new PageManager(&fileManager);
    scrollItem=new QGraphicsGridScrollItem();
    scene.addItem(scrollItem);
    msgItem=new QGraphicsSimpleBackgroundTextItem();
    scene.addItem(msgItem);
    leftDblClick=false;

    connect(scrollItem,SIGNAL(onLoadImage(int)),this,SLOT(onLoadImage(int)));
    connect(scrollItem,SIGNAL(onUnloadImage(int)),this,SLOT(onUnloadImage(int)));

    shortcutManager=ShortcutManager::getInstance();
    shortcutManager->setViewer(this);
    connect(shortcutManager,SIGNAL(registerGlobalShortcutFailed(QKeySequence&)),this,SLOT(registerGlobalShortcutFailed(QKeySequence&)));
    shortcutManager->loadFromXmlFile(runtimeConfigFile(QStringLiteral("shortcuts.xml")));

    settingsDialog = new SettingsDialog(this);
    connect(settingsDialog, SIGNAL(settingsApplied()), this, SLOT(applyDisplaySettings()));
    settingsDialog->loadSettings();
    applyDisplaySettings();

    libraryWindow = new LibraryWindow(0);
    connect(libraryWindow, &LibraryWindow::chapterActivated,
            this, &QGraphicsManagaView::onChapterActivated);
    connect(libraryWindow, &LibraryWindow::rootsChanged,
            this, &QGraphicsManagaView::onLibraryRootsChanged);
    connect(libraryWindow, &LibraryWindow::libraryClosed,
            this, &QGraphicsManagaView::onLibraryClosed);

    progressSaveTimer = new QTimer(this);
    progressSaveTimer->setSingleShot(true);
    progressSaveTimer->setInterval(400);
    connect(progressSaveTimer, &QTimer::timeout,
            this, &QGraphicsManagaView::onProgressSaveTimeout);

    setting.beginGroup("normal");
    if(setting.value("noborder").toBool())
        this->setWindowFlags(Qt::FramelessWindowHint);
    transformationMode=setting.value("transformationmode","better").toString();
    if(transformationMode=="faster")
        scrollItem->setTransformationMode(Qt::FastTransformation);
    backgroundOpacity=std::max(0.3,setting.value("backgroundOpacity").toReal());
    foregroundOpacity=std::max(0.7,setting.value("foregroundOpacity").toReal());
    moveDelta=setting.value("moveDelta").toReal();
    moveRate=setting.value("moveRate").toReal();
    moveStep=setting.value("moveStep").toReal();
    if(moveStep==0)
        moveStep=10;
    if(!setting.value("splitPage").toBool())
    {
        pageManager->setSplitMode(PageManager::SPLIT_NONE);
    }

    setting.endGroup();
    setting.beginGroup("lastread");
    QString folder=setting.value("lastfolder").toString();
    int file=setting.value("lastfile").toInt();
    qreal width=setting.value("width").toReal();
    qreal height=setting.value("height").toReal();
    ui->progressBar->installEventFilter(this);
    setting.endGroup();

    scrollItem->setVisibleArea(this->width(),this->height());
    bool cliOverridesLastRead=false;
    const QStringList args=QCoreApplication::arguments();
    for(int i=1;i<args.size();++i)
    {
        const QString &arg=args.at(i);
        if(arg.startsWith(QLatin1Char('-')))
            continue;
        cliOverridesLastRead=QFileInfo(arg).exists();
        break;
    }
    bool loadedFolder=false;
    if(folder!="" && !cliOverridesLastRead)
    {
        int rtn=load(folder);
        if(rtn!=-1)
        {
            // Prefer ReadingProgress; fall back to lastfile when no progress record.
            const ChapterProgress prog =
                ReadingProgress::instance()->chapterProgress(fileManager.currentFolder());
            if(prog.chapterPath.isEmpty() || prog.lastReadMs <= 0)
                init(pageManager->pageIndexOfFile(file));
            loadedFolder=true;
        }
    }
    // When lastfolder is empty, do not auto-load Manga Folders roots.
    // main() will open the library as the startup surface.
    if(!loadedFolder)
    {
        showMsg("Axb's MangaViewer - double click to load file.",-1);
    }
    leftAndRightButton=false;
    updateProgressBar();
    showMsg("Press 'H' for help.",5);
    showMsg(QString("moveStep:1/")+QString::number(moveStep));
    altKey=false;

    if((width>0)&&(height>0))
        this->resize(width,height);
    // Re-apply after resize so startFullscreen wins over saved window size.
    applyDisplaySettings();
}


bool QGraphicsManagaView::isMangaFolderRoot(const QString &path) const
{
    QFileInfo pathInfo(path);
    const QString canon = pathInfo.exists()
            ? pathInfo.canonicalFilePath()
            : pathInfo.absoluteFilePath();
    if(canon.isEmpty())
        return false;
    const QStringList mangaFolders = settingsDialog->mangaFolders();
    for(const QString &root : mangaFolders)
    {
        QFileInfo rootInfo(root);
        const QString rootCanon = rootInfo.exists()
                ? rootInfo.canonicalFilePath()
                : rootInfo.absoluteFilePath();
        if(!rootCanon.isEmpty() && rootCanon == canon)
            return true;
    }
    return false;
}

int QGraphicsManagaView::load(QString fileorpath)
{
    if(fileorpath=="")
        return -1;

    const PathKind kind = SeriesResolver::classify(fileorpath);
    if(isMangaFolderRoot(fileorpath) || kind == PathKind::LibraryContainer)
    {
        openLibrary();
        return -1;
    }

    QString seriesPathIfSeries;
    if(kind == PathKind::Series)
        seriesPathIfSeries = fileorpath;

    QString lastHint;
    if(!seriesPathIfSeries.isEmpty())
        lastHint = ReadingProgress::instance()->lastChapterForSeries(seriesPathIfSeries);

    const QString resolved = SeriesResolver::resolveOpenPath(fileorpath, lastHint);
    if(resolved.isEmpty())
    {
        if(kind == PathKind::Series || kind == PathKind::Empty)
            showMsg("No chapters found: "+fileorpath,5);
        else
            showMsg("Can not load path: "+fileorpath,5);
        return -1;
    }

    scrollItem->clear();
    int rtn=pageManager->setPath(resolved);

    if(rtn==-1)
    {
        showMsg("Can not load path: "+fileorpath,5);
        return -1;
    }
    int size=pageManager->size();
    if(size==0)
    {
        showMsg("Folder has no images: "+fileorpath,5);
        return -1;
    }

    const QString seriesRoot = SeriesResolver::seriesRootForChapter(resolved);
    fileManager.setSeriesRoot(seriesRoot.isEmpty() ? seriesPathIfSeries : seriesRoot);

    const ChapterProgress prog = ReadingProgress::instance()->chapterProgress(resolved);
    int index = 0;
    if(!prog.chapterPath.isEmpty() && prog.lastReadMs > 0)
    {
        index = pageManager->pageIndexOfFile(std::max(0, prog.lastPage));
    }
    else
    {
        QFileInfo file(resolved);
        if(file.isFile())
        {
            int fileIndex = fileManager.indexOf(file.fileName());
            if(fileIndex != -1)
                index = pageManager->pageIndexOfFile(fileIndex);
        }
    }

    scrollItem->setTotalItemCount(size);
    scrollItem->scrollToCell(index,0,0,0);
    scrollItem->updateView();
    hideMsg();
    showMsg("Loaded Folder:"+fileManager.currentFolder());
    showSplitMsg();
    toggleHelpMessage(true);
    updateProgressBar();
    m_hasLoadedChapter = true;

    writeLastRead(fileManager.currentFolder(),
                  pageManager->fileIndexOfPage(scrollItem->progressRow()));
    updateReadingProgress(false);
    return 0;
}

void QGraphicsManagaView::mouseMoveEvent(QMouseEvent *event)
{
    if(leftAndRightButton)
    {
        int offsetX=std::abs(lastPos.x()-event->x());
        offsetX+=std::abs(lastPos.y()-event->y());
        if(offsetX>moveDelta)
        {
            if(event->modifiers().testFlag(Qt::ControlModifier))

                scrollItem->scrollBy(0,offsetX*moveRate);
            else
                scrollItem->scrollBy(0,-offsetX*moveRate);
            scrollItem->updateView();
            lastPos=event->pos();
            updateProgressBar();

        }
        else if(offsetX<0)
        {
            lastPos=event->pos();

        }

    }

    if ((event->buttons().testFlag(Qt::LeftButton))||(event->buttons().testFlag(Qt::RightButton))) {

        move(event->globalPos() - dragPosition);

    }
}

void QGraphicsManagaView::mouseReleaseEvent(QMouseEvent *event)
{
    if(!leftAndRightButton)
    {
        QString command=modCMD(event)+"M"+(QString::number(event->button()));
        shortcutManager->getCommand(command.toUpper())->execute(this);
    }
}
void QGraphicsManagaView::mousePressEvent(QMouseEvent *event)
{
    if ((event->buttons().testFlag(Qt::LeftButton))||(event->buttons().testFlag(Qt::RightButton))) {
        dragPosition = event->globalPos() - frameGeometry().topLeft();
    }
    if((event->buttons().testFlag(Qt::LeftButton))&&(!event->buttons().testFlag(Qt::RightButton))) {
        if(leftDblClick)
        {
            QString command=modCMD(event)+"MD1";
            shortcutManager->getCommand(command.toUpper())->execute(this);
            leftDblClick=false;
        }
        else
        {
            mouseDblClickTimer=startTimer(500);
            leftDblClick=true;

        }
    }
    else if ((event->buttons().testFlag(Qt::LeftButton))&&(event->buttons().testFlag(Qt::RightButton))) {


        event->accept();
        leftAndRightButton=true;
        showMsg("Start mouse move mode.");
        ui->progressBar->setStyleSheet("QProgressBar::chunk {background-color: #05B8CC;}");
        lastPos=event->pos();

    }
    else
    {

    }

}


void QGraphicsManagaView::init(int index)
{
    scrollItem->scrollToCell(index,0,0,0);
    scrollItem->updateView();
}


void QGraphicsManagaView::adjustPages()
{


}

QGraphicsManagaView::~QGraphicsManagaView()
{
    if(libraryWindow)
    {
        libraryWindow->close();
        delete libraryWindow;
        libraryWindow = 0;
    }
    delete ui;
}

QString QGraphicsManagaView::currentPath()
{
    return fileManager.currentFolder();
}

void QGraphicsManagaView::go(qreal step)
{
    Q_UNUSED(step);
    if(pageManager->size()==0 || scrollItem->currentImageIndex()<0)
        return;
    int delta = 0-(scrollItem->currentItemSize().height()/moveStep);
    if(scrollItem->isSmoothScrollEnabled())
        scrollItem->smoothScrollBy(delta);
    else
        scrollItem->scrollBy(0,delta);
    scrollItem->updateView();
    updateProgressBar();
}
void QGraphicsManagaView::updateTitle()
{

}

void QGraphicsManagaView::leaveEvent(QEvent *event)
{
    this->setWindowOpacity(backgroundOpacity);

    this->activateWindow();
    isActiveWindow();
}

void QGraphicsManagaView::enterEvent(QEvent *event)
{
    this->setWindowOpacity(foregroundOpacity);

    this->activateWindow();

    //this->repaint(this->rect());
}

void QGraphicsManagaView::showMsg(QString msg, int timeInSecond)
{
    QStringList str=msgItem->text().split('\n');
    str<<msg;
    str.removeAll("");
    msgItem->setText(str.join("\n"));
    msgItem->setVisible(true);
    if(timeInSecond>0)
    {

        int timerId=this->startTimer(timeInSecond*1000);
        msgItem->setData(timerId,msg);
        msgtimer.append(timerId);
    }

}

void QGraphicsManagaView::timerEvent(QTimerEvent *event)
{
    int timerid=event->timerId();
    if(msgtimer.contains(timerid))
    {
        QStringList str=msgItem->text().split('\n');
        str.removeOne(msgItem->data(timerid).toString());
        str.removeAll("");
        msgItem->setText(str.join("\n"));
        msgItem->setData(timerid,QVariant());
        //msgItem->setVisible(false);
        killTimer(timerid);
        msgtimer.removeOne(timerid);
    }
    else if(timerid==mouseDblClickTimer)
    {
        leftDblClick=false;
        if(leftAndRightButton)
        {
            ui->progressBar->setStyleSheet("QProgressBar::chunk {background-color: grey;}");

            leftAndRightButton=false;
            showMsg("Stop mouse move mode.");
        }
        killTimer(timerid);
    }
    else
    {
        killTimer(timerid);
    }
}

void QGraphicsManagaView::toggleProgressBar()
{
    progressBarHeight=progressBarHeight==3?18:3;
    ui->progressBar->setTextVisible(progressBarHeight==18);
    updateLayout();
}

void QGraphicsManagaView::toggleHelpMessage(bool hide)
{

    if(helpMessageItem==NULL)
    {
        if(hide)
            return;
        QFile help(runtimeDataFile(QStringLiteral("readme.html")));
        if(help.open(QFile::ReadOnly))
        {
            helpMessageItem=new QGraphicsTextItem();
            helpMessageItem->setHtml(help.readAll());
            helpMessageItem->setTextWidth(600);
            helpMessageItem->setDefaultTextColor(Qt::white);
            scene.addItem(helpMessageItem);
            scrollItem->setVisible(false);
            msgItem->setVisible(false);
            //savedSize=size();
            //resize(helpMessageItem->boundingRect().size().toSize());
        }
        help.close();
    }
    else
    {
        helpMessageItem->hide();
        delete helpMessageItem;
        helpMessageItem=NULL;
        scrollItem->show();
        msgItem->show();
        //resize(savedSize);
    }
}

void QGraphicsManagaView::toggleSplitPage()
{
    if(pageManager->splitMode()==PageManager::SPLIT_AUTO)
    {
        pageManager->setSplitMode(PageManager::SPLIT_NONE);

    }
    else
    {
        pageManager->setSplitMode(PageManager::SPLIT_AUTO);

    }
    showSplitMsg();
    int row=scrollItem->currentRow();

    scrollItem->clear();
    scrollItem->setTotalItemCount(pageManager->size());
    scrollItem->scrollToCell(row,0,0,0);
    scrollItem->updateView();
}

void QGraphicsManagaView::toggleTransformMode()
{
    Qt::TransformationMode mode=scrollItem->transformationMode();
    if(mode==Qt::FastTransformation)
        scrollItem->setTransformationMode(Qt::SmoothTransformation);
    else
        scrollItem->setTransformationMode(Qt::FastTransformation);
    transformationMode=scrollItem->transformationMode()==Qt::FastTransformation?"faster":"better";
    showMsg("Transformation mode:"+transformationMode);
    scrollItem->prepareResize();
    scrollItem->updateView();

}

void QGraphicsManagaView::fitImage()
{
    QImage *image=scrollItem->getImage(scrollItem->currentImageIndex());
    if(image!=NULL)
    {
        QDesktopWidget* desktopWidget = QApplication::desktop();
        QRect deskRect = desktopWidget->availableGeometry();

        this->resize(image->size().boundedTo(deskRect.size()));
        if(image->size().height()>deskRect.height())
            this->move(this->x(),0);
        if(image->size().width()>deskRect.width())
            this->move(0,this->y());
    }
}

void QGraphicsManagaView::hideMsg()
{
    msgItem->setText("");
}

bool QGraphicsManagaView::eventFilter(QObject *obj, QEvent *event)
{
    if(obj==ui->progressBar)
    {
        if(event->type()==QEvent::MouseButtonPress)
        {
            QMouseEvent *mouseEvent=dynamic_cast<QMouseEvent*>(event);
            if(mouseEvent->button()==Qt::LeftButton)
            {
                int current=((qreal)mouseEvent->pos().x())/ui->progressBar->width()*pageManager->size();
                gotoPage(current-1);
                return true;
            }
            else if(mouseEvent->button()==Qt::RightButton)
            {
                int rtn=gotoDialog();
                if(rtn!=-1)
                    gotoPage(rtn<<1);
                return true;
            }
        }
    }
    return false;
}

int QGraphicsManagaView::gotoDialog()
{
    GotoDialog dialog;
    dialog.move(this->pos()+QPoint((this->width()-dialog.width())>>1,(this->height()-dialog.height())>>1));
    dialog.setWindowFlags(Qt::FramelessWindowHint);
    dialog.focusOnSpin();
    dialog.setMax(ui->progressBar->maximum());
    dialog.setCurrent(ui->progressBar->value());
    if(dialog.exec())
        return dialog.page()-1;
    else
        return -1;
}

void QGraphicsManagaView::back(qreal step)
{
    Q_UNUSED(step);
    if(pageManager->size()==0 || scrollItem->currentImageIndex()<0)
        return;
    int delta = scrollItem->currentItemSize().height()/moveStep;
    if(scrollItem->isSmoothScrollEnabled())
        scrollItem->smoothScrollBy(delta);
    else
        scrollItem->scrollBy(0,delta);
    scrollItem->updateView();
    updateProgressBar();
}

void QGraphicsManagaView::nextPage()
{
    scrollItem->scrollToCell(scrollItem->currentRow()+1,0,0,0);
    scrollItem->updateView();
    updateProgressBar();
}

void QGraphicsManagaView::perviousPage()
{
    int row=scrollItem->currentRow();
    if(row<=0)
        return;
    if(scrollItem->emptyRow(row-1))
        scrollItem->scrollToCell(row-2,0,0,0);
    else
        scrollItem->scrollToCell(row-1,0,0,0);
    scrollItem->updateView();
    updateProgressBar();
}

int QGraphicsManagaView::gotoPage(int page)
{
    scrollItem->scrollToCell(page,0,0,0);
    scrollItem->updateView();
    updateProgressBar();
    return 0;
}

void QGraphicsManagaView::dropEvent(QDropEvent *event)
{
    if(event->mimeData()->hasUrls())
    {
        QUrl url=event->mimeData()->urls().first();
        QString path=url.toLocalFile();
        QFile file(path);
        if(file.exists())
        {
            load(path);
        }
    }

}

void QGraphicsManagaView::dragEnterEvent(QDragEnterEvent *event)
{
    if(event->mimeData()->hasUrls())
    {
        QUrl url=event->mimeData()->urls().first();
        if(url.isLocalFile())
        {
            QString path=url.toLocalFile();
            QFileInfo file(path);
            if(file.isDir())
            {

                event->acceptProposedAction();
            }
            QString suffix=url.toLocalFile().split('.').last();
            if(FileManager::isSuffixAcceptable(suffix)||ZipFileLoader::isZipFile(suffix))
                event->acceptProposedAction();
        }
    }
}

void QGraphicsManagaView::resizeEvent(QResizeEvent *event)
{
    savedSize=event->size();
    updateLayout();
}

void QGraphicsManagaView::updateLayout()
{
    QSize newSize=size();
    ui->graphicsView->resize(newSize.width(),newSize.height()-progressBarHeight);
    ui->progressBar->move(0,newSize.height()-(progressBarHeight));
    ui->progressBar->setFixedHeight(progressBarHeight);
    ui->progressBar->setFixedWidth(newSize.width());
    ui->progressBar->setTextVisible(progressBarHeight==18);
    ui->graphicsView->viewport()->resize(newSize);
   // scene.setSceneRect(QRect(QPoint(0,0),newSize));
    scene.setSceneRect(QRect(QPoint(0,0),this->size()));
    scrollItem->setVisibleArea(newSize.width(),newSize.height());
    scrollItem->prepareResize();
    scrollItem->updateView();
}

void QGraphicsManagaView::setScale(qreal rate)
{

}

qreal QGraphicsManagaView::getScale( )
{
    return rate;
}

QString QGraphicsManagaView::modCMD(QInputEvent *event)
{

    QString cmd="";
    if(event->modifiers().testFlag(Qt::ControlModifier))
        cmd+="CTRL+";
    if(event->modifiers().testFlag(Qt::ShiftModifier))
        cmd+="SHIFT+";
    if(event->modifiers().testFlag(Qt::AltModifier)||altKey)
        cmd+="ALT+";

    return cmd;
}

void QGraphicsManagaView::nextChapter()
{
    if(fileManager.currentFolder().isEmpty())
    {
        showMsg("No chapter loaded");
        return;
    }
    updateReadingProgress(true);
    const QString path=fileManager.nextChapterPath();
    if(path.isEmpty())
    {
        showMsg("Last chapter");
        return;
    }
    if(load(path)!=0)
        return;
    showMsg(QFileInfo(path).fileName());
}

void QGraphicsManagaView::previousChapter()
{
    if(fileManager.currentFolder().isEmpty())
    {
        showMsg("No chapter loaded");
        return;
    }
    updateReadingProgress(true);
    const QString path=fileManager.previousChapterPath();
    if(path.isEmpty())
    {
        showMsg("First chapter");
        return;
    }
    if(load(path)!=0)
        return;
    showMsg(QFileInfo(path).fileName());
}

void QGraphicsManagaView::updateProgressBar()
{

    ui->progressBar->setMaximum(fileManager.size());

    ui->progressBar->setValue(pageManager->fileIndexOfPage(scrollItem->progressRow())+1);
    ui->progressBar->setFormat("%v/%m  "+fileManager.currentFolder());
    if(m_hasLoadedChapter)
        scheduleProgressSave();
}

QKeySequence QGraphicsManagaView::getKeySequence(QKeyEvent *event)
{

    int keyInt = event->key();
    Qt::Key key = static_cast<Qt::Key>(keyInt);
    if(key == Qt::Key_unknown){

        return QKeySequence();
    }
    // the user have clicked just and only the special keys Ctrl, Shift, Alt, Meta.
    if(key == Qt::Key_Control ||
            key == Qt::Key_Shift ||
            key == Qt::Key_Alt ||
            key == Qt::Key_Meta)
    {
        return QKeySequence();
    }

    // check for a combination of user clicks
    Qt::KeyboardModifiers modifiers = event->modifiers();

    if(modifiers & Qt::ShiftModifier)
        keyInt += Qt::SHIFT;
    if(modifiers & Qt::ControlModifier)
        keyInt += Qt::CTRL;
    if(modifiers & Qt::AltModifier)
        keyInt += Qt::ALT;
    if(modifiers & Qt::MetaModifier)
        keyInt += Qt::META;
    qDebug()<<QKeySequence(keyInt).toString(QKeySequence::NativeText);
    return QKeySequence(keyInt).toString(QKeySequence::NativeText);
}

void QGraphicsManagaView::showSplitMsg()
{
    if(pageManager->splitMode()==PageManager::SPLIT_NONE)
    {
        showMsg("Split Page:OFF");
    }
    else
    {
        showMsg("Split Page:ON");
    }
}

void QGraphicsManagaView::onLoadImage(int index)
{
    scrollItem->setImage(index,pageManager->getImage(index));

}

void QGraphicsManagaView::onUnloadImage(int index)
{
    pageManager->releaseImage(index);
}

void QGraphicsManagaView::registerGlobalShortcutFailed(QKeySequence &seq)
{
    showMsg("Failed to Register hotkey :"+seq.toString(QKeySequence::NativeText),5);
}

void QGraphicsManagaView::wheelEvent(QWheelEvent *event)
{
    QString base="";
    if(event->delta()>0)
        shortcutManager->getCommand(modCMD(event)+"WUP")->execute(this);
    else
        shortcutManager->getCommand(modCMD(event)+"WDOWN")->execute(this);
}

void QGraphicsManagaView::keyReleaseEvent(QKeyEvent *event)
{
    //event->accept();
    if(event->key()==Qt::Key_AltGr||event->key()==Qt::Key_Alt)
        altKey=false;

}

void QGraphicsManagaView::keyPressEvent(QKeyEvent *event)
{
    // Settings shortcut: Ctrl+Comma
    if(event->modifiers().testFlag(Qt::ControlModifier) && event->key() == Qt::Key_Comma)
    {
        openSettings();
        return;
    }
    if(event->modifiers().testFlag(Qt::ControlModifier) && event->key() == Qt::Key_L)
    {
        toggleLibrary();
        return;
    }

    if(event->key()==Qt::Key_AltGr||event->key()==Qt::Key_Alt)
        altKey=true;
    QString keySequence=getKeySequence(event).toString().toUpper();
    // Modifier-only presses (Ctrl before Comma, etc.) produce an empty sequence.
    // Skip them so they do not log "execute an empty command!".
    if(keySequence.isEmpty())
        return;
    bool ok;
    int tryStep=keySequence.toInt(&ok);
    if(ok)
    {
        if(tryStep==0)
            tryStep=10;
        moveStep=tryStep;
        showMsg(QString("moveStep:1/")+QString::number(moveStep));
    }
    else
        shortcutManager->getCommand(keySequence)->execute(this);
}

void QGraphicsManagaView::openSettings()
{
    settingsDialog->loadSettings();
    settingsDialog->applyToUi();
    // Persistence is the dialog's job (Apply/OK emit settingsApplied).
    if(settingsDialog->exec() == QDialog::Accepted)
    {
        // Safety net if the dialog accepted without emitting settingsApplied.
        applyDisplaySettings();
        showMsg("Settings saved.", 2);
    }
}

void QGraphicsManagaView::applyDisplaySettings()
{
    scrollItem->setSmoothScrollEnabled(settingsDialog->smoothScrolling());

    // showFullScreen() before the first show() can lose to main()'s w.show(),
    // and raw xvfb has no WM to honor fullscreen hints — set geometry too.
    // Do not force-show the reader when the library is the startup surface.
    auto applyFullscreen = [this]() {
        if(!m_hasLoadedChapter && !isVisible())
            return;
        if(settingsDialog->startFullscreen())
        {
            const QRect screenRect = QApplication::desktop()->screenGeometry(this);
            setGeometry(screenRect);
            showFullScreen();
        }
        else if(isFullScreen())
        {
            showNormal();
        }
    };
    if(isVisible())
        applyFullscreen();
    else if(m_hasLoadedChapter)
        QTimer::singleShot(0, this, applyFullscreen);

    scrollItem->setFitWidth(settingsDialog->fitWidth());
    scrollItem->setMaxWidth(settingsDialog->maxWidth());
    scrollItem->setHorizontalPageSpacing(settingsDialog->hPageSpacing());
    scrollItem->setVerticalPageSpacing(settingsDialog->vPageSpacing());

    if(pageManager->size()>0)
        scrollItem->updateView();
}

void QGraphicsManagaView::writeLastRead(const QString &chapterPath, int fileIndex)
{
    const QString iniPath=runtimeConfigFile(QStringLiteral("settings.ini"));
    QSettings s(iniPath, QSettings::IniFormat);
    s.beginGroup("lastread");
    s.setValue("lastfolder", chapterPath);
    s.setValue("lastfile", fileIndex);
    s.endGroup();
    s.sync();
}

void QGraphicsManagaView::scheduleProgressSave()
{
    if(progressSaveTimer)
        progressSaveTimer->start();
}

void QGraphicsManagaView::onProgressSaveTimeout()
{
    updateReadingProgress(false);
}

void QGraphicsManagaView::updateReadingProgress(bool forceSync)
{
    const QString chapter = fileManager.currentFolder();
    if(chapter.isEmpty() || pageManager->size() <= 0)
        return;

    const int pageCount = fileManager.size();
    const int lastPage = pageManager->fileIndexOfPage(scrollItem->progressRow());
    const bool onLastFile = pageCount > 0 && lastPage >= pageCount - 1;
    const bool completed = onLastFile;

    ReadingProgress::instance()->setChapterProgress(chapter, lastPage, pageCount, completed);

    QString root = fileManager.seriesRoot();
    if(root.isEmpty())
        root = SeriesResolver::seriesRootForChapter(chapter);
    if(!root.isEmpty())
        ReadingProgress::instance()->setLastChapterForSeries(root, chapter);

    if(forceSync)
        ReadingProgress::instance()->sync();

    writeLastRead(chapter, lastPage);
}

bool QGraphicsManagaView::hasLoadedChapter() const
{
    return m_hasLoadedChapter && pageManager && pageManager->size() > 0;
}

void QGraphicsManagaView::openLibrary()
{
    if(!libraryWindow)
        return;
    libraryWindow->setRoots(settingsDialog->mangaFolders());
    libraryWindow->refresh();
    libraryWindow->show();
    libraryWindow->raise();
    libraryWindow->activateWindow();
}

void QGraphicsManagaView::toggleLibrary()
{
    if(!libraryWindow)
        return;
    if(libraryWindow->isVisible())
    {
        libraryWindow->hide();
        if(!hasLoadedChapter())
            qApp->quit();
    }
    else
    {
        openLibrary();
    }
}

int QGraphicsManagaView::openChapter(const QString &chapterPath, int page)
{
    const int rtn = load(chapterPath);
    if(rtn == -1)
        return -1;
    init(pageManager->pageIndexOfFile(std::max(0, page)));
    if(libraryWindow && libraryWindow->isVisible())
        libraryWindow->hide();
    show();
    raise();
    activateWindow();
    return 0;
}

void QGraphicsManagaView::onChapterActivated(const QString &chapterPath, int page)
{
    openChapter(chapterPath, page);
}

void QGraphicsManagaView::onLibraryClosed()
{
    if(!hasLoadedChapter())
        qApp->quit();
}

void QGraphicsManagaView::onLibraryRootsChanged(const QStringList &roots)
{
    Q_UNUSED(roots);
    settingsDialog->loadSettings();
}

void QGraphicsManagaView::closeEvent(QCloseEvent *event)
{
    Q_UNUSED(event);
    updateReadingProgress(true);
    ReadingProgress::instance()->sync();
    // Do not sync() the long-lived startup QSettings cache — it can drop
    // [Display]/[MangaFolders] written by the settings dialog.
    const QString iniPath=runtimeConfigFile(QStringLiteral("settings.ini"));
    {
        QSettings s(iniPath, QSettings::IniFormat);
        s.beginGroup("normal");
        s.setValue("noborder",this->windowFlags().testFlag(Qt::FramelessWindowHint));
        s.setValue("backgroundOpacity",backgroundOpacity);
        s.setValue("foregroundOpacity",foregroundOpacity);
        s.setValue("splitPage",pageManager->splitMode()==PageManager::SPLIT_AUTO);
        s.setValue("transformationmode",transformationMode);
        s.setValue("moveStep",moveStep);
        s.endGroup();
        s.beginGroup("lastread");
        s.setValue("lastfolder",fileManager.currentFolder());
        s.setValue("lastfile", pageManager->size() > 0
                   ? pageManager->fileIndexOfPage(scrollItem->progressRow())
                   : 0);
        s.setValue("width",savedSize.width());
        s.setValue("height",savedSize.height());
        s.endGroup();
        s.sync();
    }
    // Refresh the member cache from disk so ~QSettings() does not clobber Display.
    QSettings fresh(iniPath, QSettings::IniFormat);
    const QStringList keys=fresh.allKeys();
    for(const QString &key : keys)
        setting.setValue(key, fresh.value(key));
}
