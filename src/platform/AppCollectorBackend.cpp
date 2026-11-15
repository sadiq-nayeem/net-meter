#include "AppCollectorBackend.h"
#include <QCryptographicHash>
#include <QDir>

namespace netmeter {
QString applicationIdentity(QString path) {
    path = QDir::cleanPath(QDir::fromNativeSeparators(path));
#ifdef Q_OS_WIN
    path = path.toCaseFolded();
#endif
    return QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex());
}
}
