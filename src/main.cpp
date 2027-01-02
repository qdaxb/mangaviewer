#include <QApplication>
#include "mainwindow.h"
#include <QDebug>
#include <QTextCodec>
#include <QString>
#include "filemanager.h"
#include <QTextCodec>
#include "qgraphicsmanagaview.h"
#include "settingsdialog.h"
#include <QFile>
int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    //QTextCodec::setCodecForTr(QTextCodec::codecForName("utf-8"));
    QGraphicsManagaView w;

    if(argc >= 2)
    {
        const QString path = QString::fromLocal8Bit(argv[1]);
        if(QFile::exists(path))
            w.load(path);
    }

    w.show();
//    SettingsDialog dialog;
//    dialog.show();
    return a.exec();
}
