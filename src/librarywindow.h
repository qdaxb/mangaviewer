#ifndef LIBRARYWINDOW_H
#define LIBRARYWINDOW_H

#include <QWidget>
#include <QStringList>
#include <QPixmap>
#include <QColor>
#include <QModelIndex>
#include "librarytypes.h"

class QStackedWidget;
class QLineEdit;
class QListView;
class QLabel;
class QPushButton;
class QStandardItemModel;
class QStandardItem;
class QKeyEvent;
class QCloseEvent;
class QShowEvent;
class LibraryScanner;
class LibraryCardDelegate;

class LibraryWindow : public QWidget
{
    Q_OBJECT
public:
    explicit LibraryWindow(QWidget *parent = 0);
    void setRoots(const QStringList &roots);
    void refresh();
    void showSeries(const QString &seriesPath);

signals:
    void chapterActivated(const QString &chapterPath, int page);
    void rootsChanged(const QStringList &roots);
    void libraryClosed();

protected:
    void keyPressEvent(QKeyEvent *event) Q_DECL_OVERRIDE;
    void closeEvent(QCloseEvent *event) Q_DECL_OVERRIDE;
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;

private slots:
    void onSeriesFound(const SeriesInfo &series);
    void onRootFailed(const QString &root, const QString &reason);
    void onScanFinished();
    void onThumbnailReady(const QString &seriesPath, const QPixmap &pixmap);
    void onProgressChanged(const QString &seriesPath, const QString &chapterPath);
    void onSearchTextChanged(const QString &text);
    void onAddFolder();
    void onRescan();
    void onSeriesActivated(const QModelIndex &index);
    void onRecentActivated(const QModelIndex &index);
    void onChapterActivated(const QModelIndex &index);
    void onBack();
    void onContinueReading();

private:
    void setupUi();
    void applyStyle();
    void startScan();
    void clearSeriesModels();
    void rebuildRecent();
    void applyFilter();
    void updateEmptyState();
    void openSeriesPage(const SeriesInfo &series);
    void populateChapterModel(const SeriesInfo &series);
    SeriesInfo seriesByPath(const QString &path) const;
    QList<QString> readMangaFoldersFromSettings() const;
    void writeMangaFoldersToSettings(const QStringList &paths);
    QStandardItem *makeSeriesItem(const SeriesInfo &series, bool compact) const;
    void updateSeriesItemVisuals(QStandardItem *item, const SeriesInfo &series) const;
    QString badgeTextFor(const SeriesInfo &series) const;
    QColor badgeColorFor(const SeriesInfo &series) const;
    void activateCurrentItem();

    QStackedWidget *m_stack;
    QWidget *m_homePage;
    QWidget *m_seriesPage;

    QLineEdit *m_search;
    QListView *m_recentView;
    QListView *m_seriesView;
    QListView *m_chapterView;
    QLabel *m_emptyLabel;
    QLabel *m_errorLabel;
    QLabel *m_seriesTitleLabel;
    QLabel *m_seriesMetaLabel;
    QPushButton *m_continueButton;
    QPushButton *m_addFolderButton;

    QStandardItemModel *m_seriesModel;
    QStandardItemModel *m_recentModel;
    QStandardItemModel *m_chapterModel;
    LibraryCardDelegate *m_cardDelegate;
    LibraryCardDelegate *m_recentDelegate;
    LibraryCardDelegate *m_chapterDelegate;

    LibraryScanner *m_scanner;
    QStringList m_roots;
    QList<SeriesInfo> m_series;
    SeriesInfo m_currentSeries;
    bool m_rootsExplicit;
    bool m_closingEmit;
};

#endif // LIBRARYWINDOW_H
