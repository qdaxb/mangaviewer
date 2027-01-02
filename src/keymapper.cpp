#include "keymapper.h"
#include <QSettings>
#include <QDebug>
#include <QApplication>
#include "common.h"
KeyMapper::KeyMapper()
{
    QSettings setting(runtimeConfigFile(QStringLiteral("settings.ini")),QSettings::IniFormat);
    setting.beginGroup("keys");
    qDebug()<<setting.value("test");
}
