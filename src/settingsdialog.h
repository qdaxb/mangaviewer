#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <QDialog>
#include <QSettings>
#include <QAbstractButton>

namespace Ui {
class SettingsDialog;
}

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = 0);
    ~SettingsDialog();

    /// Load settings from ini file
    void loadSettings();
    /// Save settings to ini file
    void saveSettings();
    void applyToUi();
    void applyFromUi();

    // Display settings
    bool fitWidth() const { return m_fitWidth; }
    bool smoothScrolling() const { return m_smoothScrolling; }
    bool startFullscreen() const { return m_startFullscreen; }
    int maxWidth() const { return m_maxWidth; }
    int hPageSpacing() const { return m_hPageSpacing; }
    int vPageSpacing() const { return m_vPageSpacing; }

    // Manga folders
    QStringList mangaFolders() const { return m_mangaFolders; }

signals:
    void settingsApplied();

public slots:
    void accept() override;

private slots:
    void onButtonClicked(QAbstractButton *button);
    void onAddFolder();
    void onRemoveFolder();
    void onMoveUp();
    void onMoveDown();
    void onFitWidthChanged(bool checked);
    void onSmoothScrollingChanged(bool checked);
    void onStartFullscreenChanged(bool checked);
    void onMaxWidthChanged(int value);
    void onHPageSpacingChanged(int value);
    void onVPageSpacingChanged(int value);

private:
    Ui::SettingsDialog *ui;
    QSettings m_setting;

    // Current values
    bool m_fitWidth;
    bool m_smoothScrolling;
    bool m_startFullscreen;
    int m_maxWidth;
    int m_hPageSpacing;
    int m_vPageSpacing;
    QStringList m_mangaFolders;

    void setupReadableStyle();
    void populateShortcutsTab();
    QString shortcutsHtmlFallback() const;
};

#endif // SETTINGSDIALOG_H
