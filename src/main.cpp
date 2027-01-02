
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
    a.setApplicationName(QStringLiteral("mangaviewer"));
    a.setApplicationVersion(QStringLiteral("1.0.0"));
    //QTextCodec::setCodecForTr(QTextCodec::codecForName("utf-8"));
    QGraphicsManagaView w;

    // CLI: mangaviewer [file-or-folder]  (overrides last-read folder)
    // Skip Qt flags (e.g. -style) and only load a path that exists.
    QStringList args = a.arguments();
    for (int i = 1; i < args.size(); ++i) {
        const QString &arg = args.at(i);
        if (arg.startsWith(QLatin1Char('-')))
            continue;
        if (QFile::exists(arg))
            w.load(arg);
        break;
    }

    w.show();
//    SettingsDialog dialog;
//    dialog.show();
    return a.exec();
}
