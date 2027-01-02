#include "shortcutmanager.h"
#include <QtXml/QDomElement>
#include <QtXml/QDomDocument>
#include <QFile>
#include <QDir>
#include <QCoreApplication>
#include "commandregistry.h"
#include "common.h"
#include <QDebug>
#include "qxtglobalshortcut.h"

ShortcutManager::ShortcutManager():mShortcuts(),mGlobalShortcuts()
{
}

void ShortcutManager::globalShortcutActived()
{
    QxtGlobalShortcut *shortcut = qobject_cast<QxtGlobalShortcut*>(sender());
    if(shortcut && mGlobalShortcuts.contains(shortcut))
        mGlobalShortcuts[shortcut]->execute(mViewer);
}

void ShortcutManager::installDefaultShortcuts()
{
    // Built-in map used when shortcuts.xml cannot be found beside the binary.
    struct DefaultBinding {
        const char *command;
        const char *key;
    };
    static const DefaultBinding defaults[] = {
        {"Go", "Space"},
        {"Go", "Down"},
        {"Back", "Backspace"},
        {"Back", "Up"},
        {"NextChapter", "Right"},
        {"PreviousChapter", "Left"},
        {"OpenFile", "O"},
        {"Close", "Q"},
        {"Close", "Esc"},
        {"ToggleHelpMessage", "H"},
        {"NextPage", "N"},
        {"NextPage", "Enter"},
        {"PreviousPage", "M"},
        {"GotoPage", "G"},
        {"ToggleProgressBar", "P"},
        {"ToggleSplitPage", "Tab"},
        {"FitImage", "F"},
        {"ToggleLibrary", "Ctrl+L"},
    };
    for (const DefaultBinding &binding : defaults) {
        mShortcuts[QString::fromLatin1(binding.key).toUpper()] =
            CommandRegistry::get(QString("Viewer") + binding.command + "Command");
    }
    qDebug() << "installed built-in default shortcuts";
}

bool ShortcutManager::loadShortcutsFromFile(const QString &fileName)
{
    QDomDocument doc("shortcut");
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    if (!doc.setContent(&file)) {
        file.close();
        return false;
    }
    file.close();

    QDomElement root = doc.documentElement();
    QDomElement child = root.firstChildElement();

    while(!child.isNull())
    {
        QString command = child.attribute("command");
        QDomElement key=child.firstChildElement();
        while(!key.isNull())
        {
            if(!key.text().isEmpty())
            {
                if(key.hasAttribute("global"))
                {
                    QString globalShortcut=key.text();
                    QxtGlobalShortcut *shortCut=new QxtGlobalShortcut();
                    QKeySequence seq(globalShortcut);
                    bool ok=shortCut->setShortcut(seq);
                    if(ok)
                    {
                        qDebug()<<"register success:"<<seq;
                        mGlobalShortcuts[shortCut]=CommandRegistry::get("Viewer"+command+"Command");
                        QObject::connect(shortCut,SIGNAL(activated()),this,SLOT(globalShortcutActived()));
                    }
                    else
                    {
                        qDebug()<<"register failed:"<<seq;
                        // Non-fatal: local shortcuts still work; X11 stub often fails here.
                        emit registerGlobalShortcutFailed(seq);
                        delete shortCut;
                    }

                }
                else
                {
                    mShortcuts[key.text().toUpper()]=CommandRegistry::get("Viewer"+command+"Command");
                }
            }

            key=key.nextSiblingElement();
        }
        child = child.nextSiblingElement();
    }
    return true;
}


void ShortcutManager::loadFromXmlFile(QString fileName)
{
    QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates;
    candidates << fileName;
    candidates << runtimeConfigFile(QStringLiteral("shortcuts.xml"));
    candidates << (appDir + "/resources/shortcuts.xml");
    candidates << QDir(appDir).filePath("resources/shortcuts.xml");

    for (const QString &candidate : candidates) {
        if (candidate.isEmpty())
            continue;
        if (loadShortcutsFromFile(candidate)) {
            qDebug() << "loaded shortcut file" << candidate;
            return;
        }
    }

    qDebug()<<"error load shortcut file";
    qDebug()<<fileName;
    installDefaultShortcuts();
}


ViewerCommand *ShortcutManager::getCommand(QString shortcut)
{
    shortcut=shortcut.toUpper();
    if(mShortcuts.contains(shortcut))
        return mShortcuts[shortcut];
    else
        return CommandRegistry::get("");
}
