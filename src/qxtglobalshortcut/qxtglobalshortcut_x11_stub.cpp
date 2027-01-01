#include "qxtglobalshortcut_p.h"
#include <QKeySequence>

quint32 QxtGlobalShortcutPrivate::nativeKeycode(Qt::Key /*keycode*/)
{
    return 0;
}

quint32 QxtGlobalShortcutPrivate::nativeModifiers(Qt::KeyboardModifiers /*modifiers*/)
{
    return 0;
}

bool QxtGlobalShortcutPrivate::registerShortcut(quint32 /*nativeKey*/, quint32 /*nativeMods*/)
{
    return false;
}

bool QxtGlobalShortcutPrivate::unregisterShortcut(quint32 /*nativeKey*/, quint32 /*nativeMods*/)
{
    return false;
}

bool QxtGlobalShortcutPrivate::nativeEventFilter(const QByteArray & /*eventType*/, void * /*message*/, long * /*result*/)
{
    return false;
}
