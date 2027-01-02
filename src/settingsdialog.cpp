#include "settingsdialog.h"
#include "ui_settingsdialog.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QDebug>

SettingsDialog::SettingsDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::SettingsDialog),
    m_setting(QApplication::applicationDirPath() + "/settings.ini", QSettings::IniFormat),
    m_fitWidth(false),
    m_smoothScrolling(true),
    m_startFullscreen(false),
    m_maxWidth(1209),
    m_hPageSpacing(18),
    m_vPageSpacing(50)
{
    ui->setupUi(this);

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

    loadSettings();
    applyToUi();
}

SettingsDialog::~SettingsDialog()
{
    delete ui;
}

void SettingsDialog::loadSettings()
{
    m_setting.beginGroup("Display");
    m_fitWidth = m_setting.value("fitWidth", false).toBool();
    m_smoothScrolling = m_setting.value("smoothScrolling", true).toBool();
    m_startFullscreen = m_setting.value("startFullscreen", false).toBool();
    m_maxWidth = m_setting.value("maxWidth", 1209).toInt();
    m_hPageSpacing = m_setting.value("hPageSpacing", 18).toInt();
    m_vPageSpacing = m_setting.value("vPageSpacing", 50).toInt();
    m_setting.endGroup();

    m_setting.beginGroup("MangaFolders");
    m_mangaFolders = m_setting.value("folders").toStringList();
    m_setting.endGroup();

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

    m_setting.beginGroup("MangaFolders");
    m_setting.setValue("folders", m_mangaFolders);
    m_setting.endGroup();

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

void SettingsDialog::onButtonClicked(QAbstractButton *button)
{
    if (ui->buttonBox->button(QDialogButtonBox::Apply) == button)
    {
        applyFromUi();
        saveSettings();
        QMessageBox::information(this, "Settings", "Settings applied successfully.");
    }
}

void SettingsDialog::onAddFolder()
{
    QString folder = QFileDialog::getExistingDirectory(this, "Select Manga Folder");
    if (!folder.isEmpty())
    {
        m_mangaFolders << folder;
        ui->listMangaFolders->addItem(folder);
    }
}

void SettingsDialog::onRemoveFolder()
{
    QList<QListWidgetItem*> items = ui->listMangaFolders->selectedItems();
    for (QListWidgetItem *item : items)
    {
        int row = ui->listMangaFolders->row(item);
        m_mangaFolders.removeAt(row);
        delete ui->listMangaFolders->takeItem(row);
    }
}

void SettingsDialog::onMoveUp()
{
    int row = ui->listMangaFolders->currentRow();
    if (row > 0)
    {
        QListWidgetItem *item = ui->listMangaFolders->takeItem(row);
        ui->listMangaFolders->insertItem(row - 1, item);
        ui->listMangaFolders->setCurrentItem(item);

        QString folder = m_mangaFolders.takeAt(row);
        m_mangaFolders.insert(row - 1, folder);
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
