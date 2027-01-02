#include "librarywindow.h"
#include "librarytheme.h"
#include "librarycarddelegate.h"
#include "libraryscanner.h"
#include "thumbnailcache.h"
#include "readingprogress.h"
#include "seriesresolver.h"
#include "common.h"

#include <QStackedWidget>
#include <QLineEdit>
#include <QListView>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QFileDialog>
#include <QSettings>
#include <QStyleFactory>
#include <QStyle>
#include <QKeyEvent>
#include <QCloseEvent>
#include <QShowEvent>
#include <QFileInfo>
#include <QDir>
#include <QScrollBar>
#include <QApplication>

namespace {

QString canonicalOrAbsolute(const QString &path)
{
    QFileInfo fi(path);
    if (!fi.exists())
        return fi.absoluteFilePath();
    const QString canon = fi.canonicalFilePath();
    return canon.isEmpty() ? fi.absoluteFilePath() : canon;
}

} // namespace

LibraryWindow::LibraryWindow(QWidget *parent)
    : QWidget(parent)
    , m_stack(0)
    , m_homePage(0)
    , m_seriesPage(0)
    , m_search(0)
    , m_recentView(0)
    , m_seriesView(0)
    , m_chapterView(0)
    , m_emptyLabel(0)
    , m_errorLabel(0)
    , m_seriesTitleLabel(0)
    , m_seriesMetaLabel(0)
    , m_continueButton(0)
    , m_addFolderButton(0)
    , m_seriesModel(0)
    , m_recentModel(0)
    , m_chapterModel(0)
    , m_cardDelegate(0)
    , m_recentDelegate(0)
    , m_chapterDelegate(0)
    , m_scanner(0)
    , m_rootsExplicit(false)
    , m_closingEmit(true)
{
    setWindowTitle(QStringLiteral("MangaViewer Library"));
    resize(1100, 740);
    setMinimumSize(800, 560);

    setAttribute(Qt::WA_TranslucentBackground, false);
    setAutoFillBackground(true);

    qRegisterMetaType<SeriesInfo>("SeriesInfo");
    qRegisterMetaType<ChapterInfo>("ChapterInfo");

    setupUi();
    applyStyle();

    m_scanner = new LibraryScanner(this);
    connect(m_scanner, &LibraryScanner::seriesFound, this, &LibraryWindow::onSeriesFound);
    connect(m_scanner, &LibraryScanner::rootFailed, this, &LibraryWindow::onRootFailed);
    connect(m_scanner, &LibraryScanner::scanFinished, this, &LibraryWindow::onScanFinished);

    connect(ThumbnailCache::instance(), &ThumbnailCache::thumbnailReady,
            this, &LibraryWindow::onThumbnailReady);
    connect(ReadingProgress::instance(), &ReadingProgress::progressChanged,
            this, &LibraryWindow::onProgressChanged);
}

void LibraryWindow::setupUi()
{
    QVBoxLayout *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_stack = new QStackedWidget(this);
    rootLayout->addWidget(m_stack);

    // ---- Home page ----
    m_homePage = new QWidget(m_stack);
    QVBoxLayout *homeLayout = new QVBoxLayout(m_homePage);
    homeLayout->setContentsMargins(0, 0, 0, 0);
    homeLayout->setSpacing(0);

    QFrame *toolbar = new QFrame(m_homePage);
    toolbar->setObjectName(QStringLiteral("toolbar"));
    toolbar->setFixedHeight(LibraryTheme::toolbarH());
    QHBoxLayout *toolbarLayout = new QHBoxLayout(toolbar);
    toolbarLayout->setContentsMargins(16, 8, 16, 8);
    toolbarLayout->setSpacing(8);

    QLabel *titleLabel = new QLabel(QStringLiteral("Library"), toolbar);
    titleLabel->setObjectName(QStringLiteral("windowTitleLabel"));
    toolbarLayout->addWidget(titleLabel);
    toolbarLayout->addStretch(1);

    m_addFolderButton = new QPushButton(QStringLiteral("Add folder"), toolbar);
    QPushButton *rescanButton = new QPushButton(QStringLiteral("Rescan"), toolbar);
    toolbarLayout->addWidget(m_addFolderButton);
    toolbarLayout->addWidget(rescanButton);
    homeLayout->addWidget(toolbar);

    QWidget *homeBody = new QWidget(m_homePage);
    QVBoxLayout *bodyLayout = new QVBoxLayout(homeBody);
    bodyLayout->setContentsMargins(16, 16, 16, 16);
    bodyLayout->setSpacing(16);

    m_search = new QLineEdit(homeBody);
    m_search->setObjectName(QStringLiteral("searchField"));
    m_search->setPlaceholderText(QStringLiteral("Search series"));
    m_search->setClearButtonEnabled(true);
    bodyLayout->addWidget(m_search);

    m_errorLabel = new QLabel(homeBody);
    m_errorLabel->setObjectName(QStringLiteral("errorLabel"));
    m_errorLabel->setWordWrap(true);
    m_errorLabel->hide();
    bodyLayout->addWidget(m_errorLabel);

    QLabel *recentHeader = new QLabel(QStringLiteral("Recently read"), homeBody);
    recentHeader->setObjectName(QStringLiteral("sectionLabel"));
    bodyLayout->addWidget(recentHeader);

    m_recentModel = new QStandardItemModel(this);
    m_recentView = new QListView(homeBody);
    m_recentView->setModel(m_recentModel);
    m_recentView->setViewMode(QListView::IconMode);
    m_recentView->setFlow(QListView::LeftToRight);
    m_recentView->setWrapping(false);
    m_recentView->setResizeMode(QListView::Adjust);
    m_recentView->setMovement(QListView::Static);
    m_recentView->setUniformItemSizes(true);
    m_recentView->setSpacing(16);
    m_recentView->setFixedHeight(LibraryTheme::recentH() + 24);
    m_recentView->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_recentView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_recentView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_recentDelegate = new LibraryCardDelegate(m_recentView);
    m_recentView->setItemDelegate(m_recentDelegate);
    bodyLayout->addWidget(m_recentView);

    QLabel *seriesHeader = new QLabel(QStringLiteral("Series"), homeBody);
    seriesHeader->setObjectName(QStringLiteral("sectionLabel"));
    bodyLayout->addWidget(seriesHeader);

    m_seriesModel = new QStandardItemModel(this);
    m_seriesView = new QListView(homeBody);
    m_seriesView->setModel(m_seriesModel);
    m_seriesView->setViewMode(QListView::IconMode);
    m_seriesView->setFlow(QListView::LeftToRight);
    m_seriesView->setWrapping(true);
    m_seriesView->setResizeMode(QListView::Adjust);
    m_seriesView->setMovement(QListView::Static);
    m_seriesView->setUniformItemSizes(true);
    m_seriesView->setSpacing(16);
    m_seriesView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_cardDelegate = new LibraryCardDelegate(m_seriesView);
    m_seriesView->setItemDelegate(m_cardDelegate);
    bodyLayout->addWidget(m_seriesView, 1);

    m_emptyLabel = new QLabel(homeBody);
    m_emptyLabel->setObjectName(QStringLiteral("emptyLabel"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);
    m_emptyLabel->hide();
    bodyLayout->addWidget(m_emptyLabel);

    homeLayout->addWidget(homeBody, 1);
    m_stack->addWidget(m_homePage);

    // ---- Series page ----
    m_seriesPage = new QWidget(m_stack);
    QVBoxLayout *seriesLayout = new QVBoxLayout(m_seriesPage);
    seriesLayout->setContentsMargins(0, 0, 0, 0);
    seriesLayout->setSpacing(0);

    QFrame *seriesBar = new QFrame(m_seriesPage);
    seriesBar->setObjectName(QStringLiteral("seriesHeader"));
    seriesBar->setMinimumHeight(LibraryTheme::toolbarH() + 20);
    QVBoxLayout *seriesBarLayout = new QVBoxLayout(seriesBar);
    seriesBarLayout->setContentsMargins(16, 10, 16, 10);
    seriesBarLayout->setSpacing(6);

    QHBoxLayout *seriesTop = new QHBoxLayout();
    seriesTop->setSpacing(12);
    QPushButton *backButton = new QPushButton(QStringLiteral("< Back"), seriesBar);
    m_seriesTitleLabel = new QLabel(seriesBar);
    m_seriesTitleLabel->setObjectName(QStringLiteral("windowTitleLabel"));
    m_continueButton = new QPushButton(QStringLiteral("Continue reading"), seriesBar);
    m_continueButton->setObjectName(QStringLiteral("accentButton"));
    seriesTop->addWidget(backButton);
    seriesTop->addWidget(m_seriesTitleLabel, 1);
    seriesTop->addWidget(m_continueButton);
    seriesBarLayout->addLayout(seriesTop);

    m_seriesMetaLabel = new QLabel(seriesBar);
    m_seriesMetaLabel->setObjectName(QStringLiteral("mutedLabel"));
    seriesBarLayout->addWidget(m_seriesMetaLabel);
    seriesLayout->addWidget(seriesBar);

    m_chapterModel = new QStandardItemModel(this);
    m_chapterView = new QListView(m_seriesPage);
    m_chapterView->setModel(m_chapterModel);
    m_chapterView->setViewMode(QListView::ListMode);
    m_chapterView->setUniformItemSizes(true);
    m_chapterView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_chapterView->setSpacing(2);
    m_chapterDelegate = new LibraryCardDelegate(m_chapterView);
    m_chapterView->setItemDelegate(m_chapterDelegate);
    seriesLayout->addWidget(m_chapterView, 1);

    m_stack->addWidget(m_seriesPage);

    connect(m_addFolderButton, &QPushButton::clicked, this, &LibraryWindow::onAddFolder);
    connect(rescanButton, &QPushButton::clicked, this, &LibraryWindow::onRescan);
    connect(m_search, &QLineEdit::textChanged, this, &LibraryWindow::onSearchTextChanged);
    connect(m_seriesView, &QListView::activated, this, &LibraryWindow::onSeriesActivated);
    connect(m_seriesView, &QListView::clicked, this, &LibraryWindow::onSeriesActivated);
    connect(m_recentView, &QListView::activated, this, &LibraryWindow::onRecentActivated);
    connect(m_recentView, &QListView::clicked, this, &LibraryWindow::onRecentActivated);
    connect(m_chapterView, &QListView::activated, this, &LibraryWindow::onChapterActivated);
    connect(m_chapterView, &QListView::clicked, this, &LibraryWindow::onChapterActivated);
    connect(backButton, &QPushButton::clicked, this, &LibraryWindow::onBack);
    connect(m_continueButton, &QPushButton::clicked, this, &LibraryWindow::onContinueReading);
}

void LibraryWindow::applyStyle()
{
    if (QStyle *fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        setStyle(fusion);
        const auto children = findChildren<QWidget *>();
        for (QWidget *child : children)
            child->setStyle(fusion);
    }

    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(LibraryTheme::bg()));
    pal.setColor(QPalette::WindowText, QColor(LibraryTheme::text()));
    pal.setColor(QPalette::Base, QColor(LibraryTheme::surface()));
    pal.setColor(QPalette::Text, QColor(LibraryTheme::text()));
    pal.setColor(QPalette::Button, QColor(LibraryTheme::surface()));
    pal.setColor(QPalette::ButtonText, QColor(LibraryTheme::text()));
    pal.setColor(QPalette::Highlight, QColor(LibraryTheme::accent()));
    pal.setColor(QPalette::HighlightedText, QColor(LibraryTheme::accentText()));
    setPalette(pal);

    setStyleSheet(LibraryTheme::styleSheet());
}

void LibraryWindow::setRoots(const QStringList &roots)
{
    m_roots.clear();
    for (const QString &root : roots) {
        if (!root.isEmpty())
            m_roots << canonicalOrAbsolute(root);
    }
    m_rootsExplicit = true;
    startScan();
}

void LibraryWindow::refresh()
{
    if (!m_rootsExplicit || m_roots.isEmpty()) {
        const QList<QString> fromSettings = readMangaFoldersFromSettings();
        if (!fromSettings.isEmpty()) {
            m_roots = fromSettings;
            m_rootsExplicit = false;
        }
    }
    startScan();
}

void LibraryWindow::showSeries(const QString &seriesPath)
{
    const SeriesInfo info = seriesByPath(seriesPath);
    if (info.path.isEmpty()) {
        // Try resolve from disk via scanner data or construct minimal info
        SeriesInfo fallback;
        fallback.path = canonicalOrAbsolute(seriesPath);
        fallback.title = QFileInfo(fallback.path).fileName();
        fallback.chapters = SeriesResolver::listChapters(fallback.path);
        fallback.coverChapterPath = fallback.chapters.isEmpty()
                ? QString()
                : fallback.chapters.first().path;
        fallback.lastChapterPath =
                ReadingProgress::instance()->lastChapterForSeries(fallback.path);
        openSeriesPage(fallback);
        return;
    }
    openSeriesPage(info);
}

void LibraryWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_series.isEmpty() && !m_scanner->isScanning())
        refresh();
}

void LibraryWindow::closeEvent(QCloseEvent *event)
{
    QWidget::closeEvent(event);
    if (m_closingEmit)
        emit libraryClosed();
}

void LibraryWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if (m_stack->currentWidget() == m_seriesPage) {
            onBack();
            return;
        }
        m_closingEmit = true;
        close();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        activateCurrentItem();
        return;
    }
    QWidget::keyPressEvent(event);
}

void LibraryWindow::startScan()
{
    clearSeriesModels();
    m_series.clear();
    m_errorLabel->clear();
    m_errorLabel->hide();
    updateEmptyState();

    m_scanner->setRoots(m_roots);
    m_scanner->scan();
}

void LibraryWindow::clearSeriesModels()
{
    m_seriesModel->clear();
    m_recentModel->clear();
}

void LibraryWindow::onSeriesFound(const SeriesInfo &series)
{
    SeriesInfo copy = series;
    if (copy.path.isEmpty())
        return;

    // Dedupe by canonical path
    for (int i = 0; i < m_series.size(); ++i) {
        if (canonicalOrAbsolute(m_series.at(i).path) == canonicalOrAbsolute(copy.path))
            return;
    }

    m_series.append(copy);
    QStandardItem *item = makeSeriesItem(copy, false);
    m_seriesModel->appendRow(item);
    applyFilter();
    updateEmptyState();

    ThumbnailCache::instance()->request(copy.path, copy.coverChapterPath);
}

void LibraryWindow::onRootFailed(const QString &root, const QString &reason)
{
    QString text = m_errorLabel->text();
    const QString line = QStringLiteral("%1: %2").arg(root, reason);
    if (!text.isEmpty())
        text += QLatin1Char('\n');
    text += line;
    m_errorLabel->setText(text);
    m_errorLabel->show();
}

void LibraryWindow::onScanFinished()
{
    rebuildRecent();
    applyFilter();
    updateEmptyState();
}

void LibraryWindow::onThumbnailReady(const QString &seriesPath, const QPixmap &pixmap)
{
    const QString key = canonicalOrAbsolute(seriesPath);
    for (int i = 0; i < m_seriesModel->rowCount(); ++i) {
        QStandardItem *item = m_seriesModel->item(i);
        if (!item)
            continue;
        if (canonicalOrAbsolute(item->data(LibraryCardDelegate::PathRole).toString()) == key) {
            item->setData(pixmap, LibraryCardDelegate::CoverRole);
            break;
        }
    }
    for (int i = 0; i < m_recentModel->rowCount(); ++i) {
        QStandardItem *item = m_recentModel->item(i);
        if (!item)
            continue;
        if (canonicalOrAbsolute(item->data(LibraryCardDelegate::PathRole).toString()) == key) {
            item->setData(pixmap, LibraryCardDelegate::CoverRole);
            break;
        }
    }
}

void LibraryWindow::onProgressChanged(const QString &seriesPath, const QString &chapterPath)
{
    Q_UNUSED(chapterPath);
    for (int i = 0; i < m_series.size(); ++i) {
        if (canonicalOrAbsolute(m_series.at(i).path) != canonicalOrAbsolute(seriesPath))
            continue;
        SeriesInfo &info = m_series[i];
        info.lastChapterPath = ReadingProgress::instance()->lastChapterForSeries(info.path);
        int completed = 0;
        int inProgress = 0;
        for (const ChapterInfo &ch : info.chapters) {
            const ReadState st = ReadingProgress::instance()->readState(ch.path);
            if (st == ReadState::Completed)
                ++completed;
            else if (st == ReadState::InProgress)
                ++inProgress;
        }
        info.completedCount = completed;
        info.inProgressCount = inProgress;
        break;
    }

    // Refresh visuals
    for (int i = 0; i < m_seriesModel->rowCount(); ++i) {
        QStandardItem *item = m_seriesModel->item(i);
        if (!item)
            continue;
        if (canonicalOrAbsolute(item->data(LibraryCardDelegate::PathRole).toString())
            == canonicalOrAbsolute(seriesPath)) {
            updateSeriesItemVisuals(item, seriesByPath(seriesPath));
            break;
        }
    }
    rebuildRecent();
    if (m_stack->currentWidget() == m_seriesPage
        && canonicalOrAbsolute(m_currentSeries.path) == canonicalOrAbsolute(seriesPath)) {
        m_currentSeries = seriesByPath(seriesPath);
        const int total = m_currentSeries.chapters.size();
        m_seriesMetaLabel->setText(
                    QStringLiteral("%1 chapters  ·  %2 completed  ·  %3 in progress")
                    .arg(total)
                    .arg(m_currentSeries.completedCount)
                    .arg(m_currentSeries.inProgressCount));
        populateChapterModel(m_currentSeries);
    }
}

void LibraryWindow::onSearchTextChanged(const QString &text)
{
    Q_UNUSED(text);
    applyFilter();
}

void LibraryWindow::applyFilter()
{
    const QString query = m_search->text().trimmed();
    for (int i = 0; i < m_seriesModel->rowCount(); ++i) {
        QStandardItem *item = m_seriesModel->item(i);
        if (!item)
            continue;
        const QString title = item->data(LibraryCardDelegate::TitleRole).toString();
        const bool visible = query.isEmpty() || title.contains(query, Qt::CaseInsensitive);
        m_seriesView->setRowHidden(i, !visible);
    }
    updateEmptyState();
}

void LibraryWindow::updateEmptyState()
{
    const bool noRoots = m_roots.isEmpty();
    bool anyVisible = false;
    for (int i = 0; i < m_seriesModel->rowCount(); ++i) {
        if (!m_seriesView->isRowHidden(i)) {
            anyVisible = true;
            break;
        }
    }

    if (noRoots) {
        m_emptyLabel->setText(QStringLiteral("Add a manga folder to build your library."));
        m_emptyLabel->show();
        m_seriesView->setVisible(false);
    } else if (!m_scanner->isScanning() && m_series.isEmpty()) {
        m_emptyLabel->setText(QStringLiteral("No series found in the configured folders."));
        m_emptyLabel->show();
        m_seriesView->setVisible(false);
    } else if (!anyVisible && !m_search->text().trimmed().isEmpty()) {
        m_emptyLabel->setText(QStringLiteral("No series match your search."));
        m_emptyLabel->show();
        m_seriesView->setVisible(true);
    } else {
        m_emptyLabel->hide();
        m_seriesView->setVisible(true);
    }
}

void LibraryWindow::rebuildRecent()
{
    m_recentModel->clear();
    const QList<SeriesProgress> recent =
            ReadingProgress::instance()->recentlyReadSeries(12);
    for (const SeriesProgress &sp : recent) {
        SeriesInfo info = seriesByPath(sp.seriesPath);
        if (info.path.isEmpty()) {
            info.path = sp.seriesPath;
            info.title = QFileInfo(sp.seriesPath).fileName();
            info.lastChapterPath = sp.lastChapterPath;
            info.chapters = SeriesResolver::listChapters(info.path);
            info.coverChapterPath = info.chapters.isEmpty()
                    ? QString()
                    : info.chapters.first().path;
        }
        QStandardItem *item = makeSeriesItem(info, true);
        m_recentModel->appendRow(item);
        QPixmap cached = ThumbnailCache::instance()->cached(info.path);
        if (!cached.isNull())
            item->setData(cached, LibraryCardDelegate::CoverRole);
        else
            ThumbnailCache::instance()->request(info.path, info.coverChapterPath);
    }
    m_recentView->setVisible(m_recentModel->rowCount() > 0);
}

QStandardItem *LibraryWindow::makeSeriesItem(const SeriesInfo &series, bool compact) const
{
    QStandardItem *item = new QStandardItem();
    item->setEditable(false);
    item->setData(compact ? 1 : 0, LibraryCardDelegate::KindRole);
    item->setData(series.path, LibraryCardDelegate::PathRole);
    item->setData(series.title, LibraryCardDelegate::TitleRole);
    item->setData(series.title, Qt::DisplayRole);
    updateSeriesItemVisuals(item, series);

    QPixmap cover = ThumbnailCache::instance()->cached(series.path);
    if (!cover.isNull())
        item->setData(cover, LibraryCardDelegate::CoverRole);
    item->setSizeHint(compact
                      ? QSize(LibraryTheme::cardW(), LibraryTheme::recentH())
                      : QSize(LibraryTheme::cardW(), LibraryTheme::cardH()));
    return item;
}

void LibraryWindow::updateSeriesItemVisuals(QStandardItem *item, const SeriesInfo &series) const
{
    if (!item)
        return;
    item->setData(series.title, LibraryCardDelegate::TitleRole);
    const int count = series.chapters.size();
    item->setData(QStringLiteral("%1 chapters").arg(count), LibraryCardDelegate::SubtitleRole);
    item->setData(badgeTextFor(series), LibraryCardDelegate::BadgeTextRole);
    item->setData(badgeColorFor(series), LibraryCardDelegate::BadgeColorRole);
}

QString LibraryWindow::badgeTextFor(const SeriesInfo &series) const
{
    const int total = series.chapters.size();
    if (total > 0 && series.completedCount >= total)
        return QStringLiteral("Done");
    if (series.completedCount == 0 && series.inProgressCount == 0)
        return QStringLiteral("New");
    return QStringLiteral("%1/%2").arg(series.completedCount).arg(total > 0 ? total : 0);
}

QColor LibraryWindow::badgeColorFor(const SeriesInfo &series) const
{
    const int total = series.chapters.size();
    if (total > 0 && series.completedCount >= total)
        return QColor(LibraryTheme::badgeDone());
    if (series.completedCount == 0 && series.inProgressCount == 0)
        return QColor(LibraryTheme::badgeUnread());
    return QColor(LibraryTheme::badgeProgress());
}

SeriesInfo LibraryWindow::seriesByPath(const QString &path) const
{
    const QString key = canonicalOrAbsolute(path);
    for (const SeriesInfo &info : m_series) {
        if (canonicalOrAbsolute(info.path) == key)
            return info;
    }
    return SeriesInfo();
}

void LibraryWindow::onSeriesActivated(const QModelIndex &index)
{
    if (!index.isValid())
        return;
    const QString path = index.data(LibraryCardDelegate::PathRole).toString();
    showSeries(path);
}

void LibraryWindow::onRecentActivated(const QModelIndex &index)
{
    onSeriesActivated(index);
}

void LibraryWindow::openSeriesPage(const SeriesInfo &series)
{
    m_currentSeries = series;
    if (m_currentSeries.chapters.isEmpty())
        m_currentSeries.chapters = SeriesResolver::listChapters(m_currentSeries.path);

    m_seriesTitleLabel->setText(m_currentSeries.title);
    const int total = m_currentSeries.chapters.size();
    m_seriesMetaLabel->setText(
                QStringLiteral("%1 chapters  ·  %2 completed  ·  %3 in progress")
                .arg(total)
                .arg(m_currentSeries.completedCount)
                .arg(m_currentSeries.inProgressCount));
    populateChapterModel(m_currentSeries);
    m_stack->setCurrentWidget(m_seriesPage);
    m_chapterView->setFocus();
}

void LibraryWindow::populateChapterModel(const SeriesInfo &series)
{
    m_chapterModel->clear();
    for (const ChapterInfo &ch : series.chapters) {
        QStandardItem *item = new QStandardItem();
        item->setEditable(false);
        item->setData(2, LibraryCardDelegate::KindRole);
        item->setData(ch.path, LibraryCardDelegate::PathRole);

        // Prefer path relative to the series root for nested chapters
        QString title = ch.title;
        const QString rel = QDir(series.path).relativeFilePath(ch.path);
        if (!rel.isEmpty()
            && rel != QLatin1String(".")
            && !rel.startsWith(QLatin1String(".."))
            && rel != QFileInfo(ch.path).fileName()) {
            title = rel;
        }

        item->setData(title, LibraryCardDelegate::TitleRole);
        item->setData(title, Qt::DisplayRole);

        const ReadState state = ReadingProgress::instance()->readState(ch.path);
        const ChapterProgress prog = ReadingProgress::instance()->chapterProgress(ch.path);
        QString stateText;
        QColor stateColor(LibraryTheme::badgeUnread());
        QString pageText;
        if (state == ReadState::Completed) {
            stateText = QStringLiteral("Completed");
            stateColor = QColor(LibraryTheme::badgeDone());
        } else if (state == ReadState::InProgress) {
            stateText = QStringLiteral("In progress");
            stateColor = QColor(LibraryTheme::badgeProgress());
            if (prog.pageCount > 0)
                pageText = QStringLiteral("page %1/%2").arg(prog.lastPage + 1).arg(prog.pageCount);
            else if (prog.lastPage > 0)
                pageText = QStringLiteral("page %1").arg(prog.lastPage + 1);
        } else {
            stateText = QStringLiteral("Unread");
            stateColor = QColor(LibraryTheme::muted());
        }
        item->setData(stateText, LibraryCardDelegate::ChapterStateRole);
        item->setData(pageText, LibraryCardDelegate::ChapterPageTextRole);
        item->setData(stateColor, LibraryCardDelegate::BadgeColorRole);
        item->setSizeHint(QSize(400, LibraryTheme::chapterRowH()));
        m_chapterModel->appendRow(item);
    }
}

void LibraryWindow::onChapterActivated(const QModelIndex &index)
{
    if (!index.isValid())
        return;
    const QString path = index.data(LibraryCardDelegate::PathRole).toString();
    const ChapterProgress prog = ReadingProgress::instance()->chapterProgress(path);
    int page = 0;
    if (!prog.chapterPath.isEmpty() || prog.lastPage > 0 || prog.completed)
        page = prog.lastPage;
    emit chapterActivated(path, page);
}

void LibraryWindow::onBack()
{
    m_stack->setCurrentWidget(m_homePage);
    m_seriesView->setFocus();
}

void LibraryWindow::onContinueReading()
{
    QString chapter = m_currentSeries.lastChapterPath;
    if (chapter.isEmpty())
        chapter = ReadingProgress::instance()->lastChapterForSeries(m_currentSeries.path);
    if (chapter.isEmpty() && !m_currentSeries.chapters.isEmpty())
        chapter = m_currentSeries.chapters.first().path;
    if (chapter.isEmpty())
        return;

    const ChapterProgress prog = ReadingProgress::instance()->chapterProgress(chapter);
    int page = 0;
    if (!prog.chapterPath.isEmpty() || prog.lastPage > 0 || prog.completed)
        page = prog.lastPage;
    emit chapterActivated(chapter, page);
}

void LibraryWindow::onAddFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(
                this,
                QStringLiteral("Add manga folder"),
                QString(),
                QFileDialog::ShowDirsOnly | QFileDialog::DontUseNativeDialog);
    if (dir.isEmpty())
        return;

    const QString path = canonicalOrAbsolute(dir);
    QStringList roots = m_roots;
    bool exists = false;
    for (const QString &r : roots) {
        if (canonicalOrAbsolute(r) == path) {
            exists = true;
            break;
        }
    }
    if (!exists)
        roots << path;

    writeMangaFoldersToSettings(roots);
    m_roots = roots;
    m_rootsExplicit = true;
    emit rootsChanged(m_roots);
    startScan();
}

void LibraryWindow::onRescan()
{
    refresh();
}

void LibraryWindow::activateCurrentItem()
{
    if (m_stack->currentWidget() == m_seriesPage) {
        const QModelIndex idx = m_chapterView->currentIndex();
        if (idx.isValid())
            onChapterActivated(idx);
        return;
    }
    if (m_seriesView->hasFocus()) {
        const QModelIndex idx = m_seriesView->currentIndex();
        if (idx.isValid())
            onSeriesActivated(idx);
        return;
    }
    if (m_recentView->hasFocus()) {
        const QModelIndex idx = m_recentView->currentIndex();
        if (idx.isValid())
            onRecentActivated(idx);
    }
}

QList<QString> LibraryWindow::readMangaFoldersFromSettings() const
{
    QList<QString> folders;
    QSettings s(runtimeConfigFile(QStringLiteral("settings.ini")), QSettings::IniFormat);

    const int arraySize = s.beginReadArray(QStringLiteral("MangaFolders"));
    if (arraySize > 0) {
        for (int i = 0; i < arraySize; ++i) {
            s.setArrayIndex(i);
            const QString path = s.value(QStringLiteral("path")).toString();
            if (!path.isEmpty())
                folders << path;
        }
        s.endArray();
    } else {
        s.endArray();
        s.beginGroup(QStringLiteral("MangaFolders"));
        const QVariant foldersVar = s.value(QStringLiteral("folders"));
        s.endGroup();
        if (foldersVar.isValid()) {
            const QString asString = foldersVar.toString();
            if (!asString.isEmpty()
                && asString != QLatin1String("@Invalid()")
                && !asString.startsWith(QLatin1String("@"))) {
                folders = foldersVar.toStringList();
            } else if (foldersVar.canConvert<QStringList>()
                       && asString != QLatin1String("@Invalid()")) {
                const QStringList list = foldersVar.toStringList();
                for (const QString &path : list) {
                    if (!path.isEmpty() && path != QLatin1String("@Invalid()"))
                        folders << path;
                }
            }
        }
    }
    return folders;
}

void LibraryWindow::writeMangaFoldersToSettings(const QStringList &paths)
{
    QSettings s(runtimeConfigFile(QStringLiteral("settings.ini")), QSettings::IniFormat);
    s.remove(QStringLiteral("MangaFolders"));
    s.beginWriteArray(QStringLiteral("MangaFolders"), paths.size());
    for (int i = 0; i < paths.size(); ++i) {
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("path"), paths.at(i));
    }
    s.endArray();
    s.sync();
}
