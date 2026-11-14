#include "SingleInstance.h"
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QTimer>

namespace netmeter {
SingleInstance::SingleInstance(QString directory, QObject* parent) : QObject(parent), directory_(std::move(directory)) {
    connect(&server_, &QLocalServer::newConnection, this, [this] {
        while (auto* socket = server_.nextPendingConnection()) {
            socket->setReadBufferSize(32);
            auto processed = std::make_shared<bool>(false);
            const auto read = [this, socket, processed] {
                if (*processed || !socket->canReadLine()) return;
                *processed = true;
                if (socket->readLine(32) == "show\n") {
                    emit activationRequested();
                    socket->write("ok\n");
                    socket->flush();
                }
                socket->disconnectFromServer();
            };
            connect(socket, &QLocalSocket::readyRead, this, read);
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            QTimer::singleShot(2000, socket, [socket] { socket->abort(); socket->deleteLater(); });
            read();
        }
    });
}
SingleInstance::Result SingleInstance::acquire() {
    const auto directory = directory_.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) : directory_;
    if (directory.isEmpty() || !QDir().mkpath(directory)) {
        error_ = "Cannot create the per-user application data directory.";
        return Result::Error;
    }
    const auto name = "netmeter-" + QString::fromLatin1(QCryptographicHash::hash(directory.toUtf8(), QCryptographicHash::Sha256).toHex().left(24));
    lock_ = std::make_unique<QLockFile>(directory + "/instance.lock");
    lock_->setStaleLockTime(0);
    if (!lock_->tryLock(0)) {
        QString activationError;
        for (int attempt = 0; attempt < 10; ++attempt) {
            QLocalSocket socket;
            socket.connectToServer(name);
            if (socket.state() == QLocalSocket::ConnectedState || socket.waitForConnected(200)) {
                if (socket.write("show\n") == 5) {
                    socket.flush();
                    if (socket.bytesAvailable() > 0 || socket.waitForReadyRead(1000)) {
                        if (socket.readAll().startsWith("ok\n"))
                            return Result::ActivatedExisting;
                    }
                }
            }
            activationError = socket.errorString();
            // Also handles the narrow first-launch race before the server starts listening.
            QEventLoop delay;
            QTimer::singleShot(100, &delay, &QEventLoop::quit);
            delay.exec();
        }
        error_ = "NetMeter is already running, but could not be activated: " + activationError;
        return Result::Error;
    }
    QLocalServer::removeServer(name);
    server_.setSocketOptions(QLocalServer::UserAccessOption);
    if (!server_.listen(name)) {
        error_ = "Cannot start the per-user activation server: " + server_.errorString();
        return Result::Error;
    }
    return Result::Primary;
}
} // namespace netmeter
