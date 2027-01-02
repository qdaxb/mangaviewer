#include "settingsdialog.h"
#include "ui_settingsdialog.h"
#include "common.h"
#include <QApplication>
#include <QFileDialog>
#include <QMessageBox>
#include <QDebug>
#include <QFile>
#include <QDir>
#include <QDomDocument>
#include <QMap>
#include <QVector>
#include <QPalette>
#include <QStyleFactory>
#include <algorithm>

namespace {

QString friendlyCommandName(const QString &command)
{
    static const QMap<QString, QString> names = {
        {QStringLiteral("OpenFile"), QStringLiteral("Open file or folder")},
        {QStringLiteral("NextPage"), QStringLiteral("Next page")},
        {QStringLiteral("PreviousPage"), QStringLiteral("Previous page")},
        {QStringLiteral("Go"), QStringLiteral("Scroll down")},
        {QStringLiteral("Back"), QStringLiteral("Scroll up")},
        {QStringLiteral("NextChapter"), QStringLiteral("Next chapter")},
        {QStringLiteral("PreviousChapter"), QStringLiteral("Previous chapter")},
        {QStringLiteral("Close"), QStringLiteral("Quit")},
        {QStringLiteral("ToggleProgressBar"), QStringLiteral("Toggle progress bar")},
        {QStringLiteral("ToggleHelpMessage"), QStringLiteral("Show help")},
        {QStringLiteral("ToggleSplitPage"), QStringLiteral("Toggle split page")},
        {QStringLiteral("GotoPage"), QStringLiteral("Go to page")},
        {QStringLiteral("FitImage"), QStringLiteral("Fit image to window")},
        {QStringLiteral("FullImage"), QStringLiteral("Fullscreen")},
        {QStringLiteral("TransformationMode"), QStringLiteral("Toggle transformation mode")},
        {QStringLiteral("ToggleHide"), QStringLiteral("Toggle hide")},
        {QStringLiteral("HeightScaleUp"), QStringLiteral("Height scale up")},
        {QStringLiteral("HeightScaleDown"), QStringLiteral("Height scale down")},
        {QStringLiteral("WidthScaleUp"), QStringLiteral("Width scale up")},
        {QStringLiteral("WidthScaleDown"), QStringLiteral("Width scale down")},
        {QStringLiteral("ToggleLibrary"), QStringLiteral("Toggle library")},
    };
    return names.value(command, command);
}

QString formatKeyLabel(QString key)
{
    if (key.compare(QStringLiteral("esc"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Esc");
    if (key.compare(QStringLiteral("enter"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Enter");
    if (key.compare(QStringLiteral("space"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Space");
    if (key.compare(QStringLiteral("tab"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Tab");
    if (key.compare(QStringLiteral("backspace"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Backspace");
    if (key.compare(QStringLiteral("up"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Up");
    if (key.compare(QStringLiteral("down"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Down");
    if (key.compare(QStringLiteral("left"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Left");
    if (key.compare(QStringLiteral("right"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Right");
    if (key.size() == 1)
        return key.toUpper();
    return key;
}

} // namespace

SettingsDialog::SettingsDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::SettingsDialog),
    m_setting(runtimeConfigFile(QStringLiteral("settings.ini")), QSettings::IniFormat),
    m_fitWidth(true),
    m_smoothScrolling(true),
    m_startFullscreen(false),
    m_maxWidth(1209),
    m_hPageSpacing(18),
    m_vPageSpacing(50)
{
    ui->setupUi(this);
    setupReadableStyle();

    // Connect signals
    connect(ui->checkFitWidth, &QCheckBox::toggled, this, &SettingsDialog::onFitWidthChanged);
    connect(ui->checkSmoothScrolling, &QCheckBox::toggled, this, &SettingsDialog::onSmoothScrollingChanged);
    connect(ui->checkStartFullscreen, &QCheckBox::toggled, this, &SettingsDialog::onStartFullscreenChanged);
    connect(ui->spinMaxWidth, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsDialog::onMaxWidthChanged);
    connect(ui->spinHPageSpacing, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsDialog::onHPageSpacingChanged);
    connect(ui->spinVPageSpacing, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsDialog::onVPageSpacingChanged);
    connect(ui->btnAddFolder, &QPushButton::clicked, this, &SettingsDialog::onAddFolder);
    connect(ui->btnRemoveFolder, &QPushButton::clicked, this, &SettingsDialog::onRemoveFolder);
    connect(ui->btnMoveUp, &QPushButton::clicked, this, &SettingsDialog::onMoveUp);
    connect(ui->btnMoveDown, &QPushButton::clicked, this, &SettingsDialog::onMoveDown);

    loadSettings();
    applyToUi();
    populateShortcutsTab();
}

SettingsDialog::~SettingsDialog()
{
    delete ui;
}

void SettingsDialog::setupReadableStyle()
{
    setAttribute(Qt::WA_TranslucentBackground, false);
    setAutoFillBackground(true);
    if (QStyle *fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        setStyle(fusion);
        const auto children = findChildren<QWidget*>();
        for (QWidget *child : children)
            child->setStyle(fusion);
    }

    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor("#f4f4f1"));
    pal.setColor(QPalette::WindowText, QColor("#1a1a1a"));
    pal.setColor(QPalette::Base, QColor("#ffffff"));
    pal.setColor(QPalette::Text, QColor("#1a1a1a"));
    pal.setColor(QPalette::Button, QColor("#e6e6e2"));
    pal.setColor(QPalette::ButtonText, QColor("#1a1a1a"));
    pal.setColor(QPalette::Highlight, QColor("#3a6ea5"));
    pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    setPalette(pal);

    const QString style = QStringLiteral(
        "SettingsDialog {"
        "  background-color: #f4f4f1;"
        "  color: #1a1a1a;"
        "}"
        "QTabWidget::pane {"
        "  border: 1px solid #b0b0b0;"
        "  background-color: #f4f4f1;"
        "}"
        "QTabBar::tab {"
        "  background-color: #d8d8d4;"
        "  color: #1a1a1a;"
        "  padding: 6px 12px;"
        "  border: 1px solid #b0b0b0;"
        "  margin-right: 2px;"
        "}"
        "QTabBar::tab:selected {"
        "  background-color: #f4f4f1;"
        "  font-weight: bold;"
        "}"
        "QLabel, QCheckBox {"
        "  color: #1a1a1a;"
        "  background-color: transparent;"
        "}"
        "QSpinBox {"
        "  background-color: #ffffff;"
        "  color: #1a1a1a;"
        "  border: 1px solid #8a8a8a;"
        "  padding: 2px;"
        "}"
        "QSpinBox::up-button, QSpinBox::down-button {"
        "  background-color: #e6e6e2;"
        "  border: 1px solid #8a8a8a;"
        "  width: 16px;"
        "}"
        "QListWidget, QTextEdit {"
        "  background-color: #ffffff;"
        "  color: #1a1a1a;"
        "  border: 1px solid #8a8a8a;"
        "  selection-background-color: #3a6ea5;"
        "  selection-color: #ffffff;"
        "}"
        "QPushButton {"
        "  background-color: #e6e6e2;"
        "  color: #1a1a1a;"
        "  border: 1px solid #8a8a8a;"
        "  padding: 4px 10px;"
        "}"
        "QPushButton:hover {"
        "  background-color: #d2d2ce;"
        "}"
        "QPushButton:pressed {"
        "  background-color: #c0c0bc;"
        "}"
        "QDialogButtonBox QPushButton {"
        "  min-width: 80px;"
        "  background-color: #e6e6e2;"
        "  color: #1a1a1a;"
        "}"
    );
    setStyleSheet(style);

    const QString buttonStyle = QStringLiteral(
        "QPushButton { background-color: #e6e6e2; color: #1a1a1a;"
        "  border: 1px solid #8a8a8a; padding: 4px 12px; min-width: 80px; }"
        "QPushButton:hover { background-color: #d2d2ce; }"
        "QPushButton:pressed { background-color: #c0c0bc; }");
    for (QAbstractButton *btn : ui->buttonBox->buttons()) {
        btn->setAutoFillBackground(true);
        btn->setStyleSheet(buttonStyle);
    }
}

void SettingsDialog::loadSettings()
{
    // Re-read from disk so Cancel recovery and restart see fresh values.
    m_setting.sync();

    m_setting.beginGroup("Display");
    m_fitWidth = m_setting.value("fitWidth", true).toBool();
    m_smoothScrolling = m_setting.value("smoothScrolling", true).toBool();
    m_startFullscreen = m_setting.value("startFullscreen", false).toBool();
    m_maxWidth = m_setting.value("maxWidth", 1209).toInt();
    m_hPageSpacing = m_setting.value("hPageSpacing", 18).toInt();
    m_vPageSpacing = m_setting.value("vPageSpacing", 50).toInt();
    m_setting.endGroup();

    m_mangaFolders.clear();
    const int arraySize = m_setting.beginReadArray("MangaFolders");
    if (arraySize > 0) {
        for (int i = 0; i < arraySize; ++i) {
            m_setting.setArrayIndex(i);
            const QString path = m_setting.value("path").toString();
            if (!path.isEmpty())
                m_mangaFolders << path;
        }
        m_setting.endArray();
    } else {
        m_setting.endArray();
        // Legacy QStringList form under MangaFolders/folders
        m_setting.beginGroup("MangaFolders");
        const QVariant folders = m_setting.value("folders");
        m_setting.endGroup();
        if (folders.isValid()) {
            const QString asString = folders.toString();
            if (!asString.isEmpty()
                && asString != QLatin1String("@Invalid()")
                && !asString.startsWith(QLatin1String("@"))) {
                m_mangaFolders = folders.toStringList();
            } else if (folders.canConvert<QStringList>()
                       && asString != QLatin1String("@Invalid()")) {
                const QStringList list = folders.toStringList();
                for (const QString &path : list) {
                    if (!path.isEmpty() && path != QLatin1String("@Invalid()"))
                        m_mangaFolders << path;
                }
            }
        }
    }

    qDebug() << "Settings loaded:" << m_fitWidth << m_smoothScrolling << m_maxWidth << m_hPageSpacing << m_vPageSpacing;
}

void SettingsDialog::saveSettings()
{
    m_setting.beginGroup("Display");
    m_setting.setValue("fitWidth", m_fitWidth);
    m_setting.setValue("smoothScrolling", m_smoothScrolling);
    m_setting.setValue("startFullscreen", m_startFullscreen);
    m_setting.setValue("maxWidth", m_maxWidth);
    m_setting.setValue("hPageSpacing", m_hPageSpacing);
    m_setting.setValue("vPageSpacing", m_vPageSpacing);
    m_setting.endGroup();

    // Stable numbered form; empty list must not become folders=@Invalid()
    m_setting.remove("MangaFolders");
    m_setting.beginWriteArray("MangaFolders", m_mangaFolders.size());
    for (int i = 0; i < m_mangaFolders.size(); ++i) {
        m_setting.setArrayIndex(i);
        m_setting.setValue("path", m_mangaFolders.at(i));
    }
    m_setting.endArray();

    m_setting.sync();

    qDebug() << "Settings saved:" << m_fitWidth << m_smoothScrolling << m_maxWidth << m_hPageSpacing << m_vPageSpacing;
}

void SettingsDialog::applyToUi()
{
    ui->checkFitWidth->setChecked(m_fitWidth);
    ui->checkSmoothScrolling->setChecked(m_smoothScrolling);
    ui->checkStartFullscreen->setChecked(m_startFullscreen);
    ui->spinMaxWidth->setValue(m_maxWidth);
    ui->spinHPageSpacing->setValue(m_hPageSpacing);
    ui->spinVPageSpacing->setValue(m_vPageSpacing);

    ui->listMangaFolders->clear();
    ui->listMangaFolders->addItems(m_mangaFolders);
}

void SettingsDialog::applyFromUi()
{
    m_fitWidth = ui->checkFitWidth->isChecked();
    m_smoothScrolling = ui->checkSmoothScrolling->isChecked();
    m_startFullscreen = ui->checkStartFullscreen->isChecked();
    m_maxWidth = ui->spinMaxWidth->value();
    m_hPageSpacing = ui->spinHPageSpacing->value();
    m_vPageSpacing = ui->spinVPageSpacing->value();

    m_mangaFolders.clear();
    for (int i = 0; i < ui->listMangaFolders->count(); ++i)
        m_mangaFolders << ui->listMangaFolders->item(i)->text();
}

void SettingsDialog::accept()
{
    applyFromUi();
    saveSettings();
    emit settingsApplied();
    QDialog::accept();
}

void SettingsDialog::onButtonClicked(QAbstractButton *button)
{
    if (ui->buttonBox->button(QDialogButtonBox::Apply) == button)
    {
        applyFromUi();
        saveSettings();
        emit settingsApplied();
        QMessageBox msg(QMessageBox::Information, QStringLiteral("Settings"),
                        QStringLiteral("Settings applied successfully."),
                        QMessageBox::Ok, this);
        msg.setAttribute(Qt::WA_TranslucentBackground, false);
        msg.setAutoFillBackground(true);
        msg.setStyleSheet(QStringLiteral(
            "QMessageBox { background-color: #f4f4f1; color: #1a1a1a; }"
            "QLabel { color: #1a1a1a; background-color: #f4f4f1; }"
            "QPushButton { background-color: #e6e6e2; color: #1a1a1a;"
            "  border: 1px solid #8a8a8a; padding: 4px 12px; min-width: 72px; }"));
        msg.exec();
    }
}

void SettingsDialog::onAddFolder()
{
    QFileDialog dialog(this, QStringLiteral("Select Manga Folder"));
    dialog.setFileMode(QFileDialog::Directory);
    dialog.setOption(QFileDialog::ShowDirsOnly, true);
    dialog.setStyleSheet(styleSheet());
    dialog.setAttribute(Qt::WA_TranslucentBackground, false);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const QStringList selected = dialog.selectedFiles();
    if (selected.isEmpty())
        return;
    const QString folder = selected.first();
    if (!folder.isEmpty())
    {
        m_mangaFolders << folder;
        ui->listMangaFolders->addItem(folder);
    }
}

void SettingsDialog::onRemoveFolder()
{
    QList<QListWidgetItem*> items = ui->listMangaFolders->selectedItems();
    QVector<int> rows;
    rows.reserve(items.size());
    for (QListWidgetItem *item : items)
        rows.append(ui->listMangaFolders->row(item));
    std::sort(rows.begin(), rows.end(), std::greater<int>());

    for (int row : rows)
    {
        if (row >= 0
            && row < m_mangaFolders.size()
            && row < ui->listMangaFolders->count())
        {
            m_mangaFolders.removeAt(row);
            delete ui->listMangaFolders->takeItem(row);
        }
    }
}

void SettingsDialog::onMoveUp()
{
    int row = ui->listMangaFolders->currentRow();
    if (row > 0
        && row < m_mangaFolders.size()
        && row < ui->listMangaFolders->count())
    {
        QListWidgetItem *item = ui->listMangaFolders->takeItem(row);
        ui->listMangaFolders->insertItem(row - 1, item);
        ui->listMangaFolders->setCurrentItem(item);

        QString folder = m_mangaFolders.takeAt(row);
        m_mangaFolders.insert(row - 1, folder);
    }
}

void SettingsDialog::onMoveDown()
{
    int row = ui->listMangaFolders->currentRow();
    if (row >= 0
        && row + 1 < m_mangaFolders.size()
        && row + 1 < ui->listMangaFolders->count())
    {
        QListWidgetItem *item = ui->listMangaFolders->takeItem(row);
        ui->listMangaFolders->insertItem(row + 1, item);
        ui->listMangaFolders->setCurrentItem(item);

        QString folder = m_mangaFolders.takeAt(row);
        m_mangaFolders.insert(row + 1, folder);
    }
}

void SettingsDialog::onFitWidthChanged(bool checked)
{
    m_fitWidth = checked;
}

void SettingsDialog::onSmoothScrollingChanged(bool checked)
{
    m_smoothScrolling = checked;
}

void SettingsDialog::onStartFullscreenChanged(bool checked)
{
    m_startFullscreen = checked;
}

void SettingsDialog::onMaxWidthChanged(int value)
{
    m_maxWidth = value;
}

void SettingsDialog::onHPageSpacingChanged(int value)
{
    m_hPageSpacing = value;
}

void SettingsDialog::onVPageSpacingChanged(int value)
{
    m_vPageSpacing = value;
}

QString SettingsDialog::shortcutsHtmlFallback() const
{
    return QStringLiteral(
        "<p>Ctrl+Comma: Settings</p>"
        "<p>Ctrl+L: Toggle library</p>"
        "<p>Space / Down: Scroll down</p>"
        "<p>Backspace / Up: Scroll up</p>"
        "<p>Right: Next chapter</p>"
        "<p>Left: Previous chapter</p>"
        "<p>N / Enter: Next page</p>"
        "<p>M: Previous page</p>"
        "<p>G: Go to page</p>"
        "<p>P: Toggle progress bar</p>"
        "<p>Right-click + Left-click: Drag/scroll mode</p>"
        "<p>Tab: Toggle split page</p>"
        "<p>F: Fit image to window</p>"
        "<p>Shift+F: Fullscreen</p>"
        "<p>O / Double-click: Open file or folder</p>"
        "<p>Q / Esc: Quit</p>"
        "<p>H: Show help</p>");
}

void SettingsDialog::populateShortcutsTab()
{
    const QString appDir = QApplication::applicationDirPath();
    QStringList candidates;
    candidates << runtimeConfigFile(QStringLiteral("shortcuts.xml"))
               << (appDir + QStringLiteral("/shortcuts.xml"))
               << (appDir + QStringLiteral("/resources/shortcuts.xml"));

    QString xmlPath;
    for (const QString &path : candidates) {
        if (QFile::exists(path)) {
            xmlPath = path;
            break;
        }
    }

    if (xmlPath.isEmpty()) {
        ui->textShortcuts->setHtml(shortcutsHtmlFallback());
        return;
    }

    QFile file(xmlPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        ui->textShortcuts->setHtml(shortcutsHtmlFallback());
        return;
    }

    QDomDocument doc;
    QString errorMsg;
    int errorLine = 0;
    int errorColumn = 0;
    if (!doc.setContent(&file, &errorMsg, &errorLine, &errorColumn)) {
        qDebug() << "Failed to parse shortcuts.xml:" << errorMsg << errorLine << errorColumn;
        ui->textShortcuts->setHtml(shortcutsHtmlFallback());
        return;
    }
    file.close();

    QStringList lines;
    lines << QStringLiteral("<p><b>Ctrl+Comma:</b> Settings</p>");

    const QDomNodeList shortcuts = doc.elementsByTagName(QStringLiteral("shortcut"));
    for (int i = 0; i < shortcuts.size(); ++i) {
        const QDomElement shortcut = shortcuts.at(i).toElement();
        const QString command = shortcut.attribute(QStringLiteral("command"));
        if (command.isEmpty())
            continue;

        QStringList keys;
        const QDomNodeList keyNodes = shortcut.elementsByTagName(QStringLiteral("key"));
        for (int k = 0; k < keyNodes.size(); ++k) {
            const QDomElement keyElem = keyNodes.at(k).toElement();
            const QString text = keyElem.text().trimmed();
            if (text.isEmpty())
                continue;
            // Skip mouse / wheel pseudo-keys in the human-readable list
            if (text.startsWith(QStringLiteral("MD"))
                || text.contains(QStringLiteral("Wdown"), Qt::CaseInsensitive)
                || text.contains(QStringLiteral("Wup"), Qt::CaseInsensitive))
                continue;
            keys << formatKeyLabel(text);
        }
        if (keys.isEmpty())
            continue;

        lines << QStringLiteral("<p><b>%1:</b> %2</p>")
                     .arg(keys.join(QStringLiteral(" / ")),
                          friendlyCommandName(command));
    }

    // Ensure bindings omitted from older hardcoded HTML are always present
    // even if the XML parser somehow skipped them.
    const QString joined = lines.join(QString());
    auto ensureLine = [&](const QString &needle, const QString &line) {
        if (!joined.contains(needle, Qt::CaseInsensitive))
            lines << line;
    };
    ensureLine(QStringLiteral(">N /"), QStringLiteral("<p><b>N / Enter:</b> Next page</p>"));
    ensureLine(QStringLiteral(">G:"), QStringLiteral("<p><b>G:</b> Go to page</p>"));
    ensureLine(QStringLiteral(">P:"), QStringLiteral("<p><b>P:</b> Toggle progress bar</p>"));
    ensureLine(QStringLiteral(">M:"), QStringLiteral("<p><b>M:</b> Previous page</p>"));
    ensureLine(QStringLiteral(">Tab:"), QStringLiteral("<p><b>Tab:</b> Toggle split page</p>"));
    ensureLine(QStringLiteral(">F:"), QStringLiteral("<p><b>F:</b> Fit image to window</p>"));
    ensureLine(QStringLiteral("Shift+F"), QStringLiteral("<p><b>Shift+F:</b> Fullscreen</p>"));
    ensureLine(QStringLiteral(">Right:"), QStringLiteral("<p><b>Right:</b> Next chapter</p>"));
    ensureLine(QStringLiteral(">Left:"), QStringLiteral("<p><b>Left:</b> Previous chapter</p>"));

    ui->textShortcuts->setHtml(lines.join(QString()));
}
