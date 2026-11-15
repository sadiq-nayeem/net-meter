#include "AppCollectorBackend.h"
#include "core/NetworkTypes.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QLocalSocket>
#include <QTimer>
#include <QUuid>
#include <map>
#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace netmeter {
namespace {
qint64 requestingProcess(QLocalSocket& socket) {
#ifdef Q_OS_WIN
    ULONG pid = 0;
    return GetNamedPipeServerProcessId(reinterpret_cast<HANDLE>(socket.socketDescriptor()), &pid) ? qint64(pid) : -1;
#else
    struct ucred credentials{}; socklen_t size = sizeof(credentials);
    return getsockopt(int(socket.socketDescriptor()), SOL_SOCKET, SO_PEERCRED, &credentials, &size) == 0 ? credentials.pid : -1;
#endif
}
void send(QLocalSocket& socket, const QJsonObject& value) { socket.write(QJsonDocument(value).toJson(QJsonDocument::Compact) + '\n'); }
}
int runAppCollector(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 4 || args[2].isEmpty() || args[3].size() != 64) return 2;
    const auto secret = args[3];
    QLocalSocket socket; socket.setReadBufferSize(2 * 1024 * 1024);
    socket.connectToServer(args[2]); if (!socket.waitForConnected(5000)) return 3;
    const auto userProcess = requestingProcess(socket);
    if (userProcess <= 0) return 4;
    send(socket, {{"hello",secret}});
    auto backend = makeAppCollectorBackend(); bool authenticated = false, started = false, paused = true;
    QString epoch; QString interfaceId; quint64 sequence = 0; int revision = 0;
    auto previous = Clock::now();
    QTimer timeout; timeout.setSingleShot(true); timeout.start(5000);
    QObject::connect(&timeout, &QTimer::timeout, &app, &QCoreApplication::quit);
    QTimer timer; timer.setInterval(1000);
    QObject::connect(&socket, &QLocalSocket::disconnected, &app, &QCoreApplication::quit);
    QObject::connect(&socket, &QLocalSocket::readyRead, &app, [&] {
        if (socket.bytesAvailable() > 1024 * 1024) { app.quit(); return; }
        while (socket.canReadLine()) {
            const auto object = QJsonDocument::fromJson(socket.readLine()).object();
            if (!authenticated) {
                if (object.value("auth").toString() != secret) { app.quit(); return; }
                authenticated = true; timeout.stop();
            }
            if (!object.contains("index")) continue;
            const auto index = quint32(object.value("index").toDouble());
            paused = object.value("paused").toBool(true) || !index;
            if (!started) {
                started = backend->start(paused ? 0 : index, userProcess);
                if (!started) {
                    send(socket, {{"error",backend->error()}, {"permission",backend->permissionRequired()}});
                    socket.flush(); socket.waitForBytesWritten(1000); app.quit(); return;
                }
            } else if (!backend->selectInterface(paused ? 0 : index)) {
                send(socket, {{"error",backend->error()}}); app.quit(); return;
            }
            backend->take(); // Discard data straddling a configuration boundary.
            interfaceId = object.value("interface").toString(); revision = object.value("revision").toInt();
            epoch = QUuid::createUuid().toString(QUuid::WithoutBraces); sequence = 0; previous = Clock::now();
            send(socket, {{"ready",true}}); timer.start();
        }
    });
    QObject::connect(&timer, &QTimer::timeout, &app, [&] {
        if (!started) return;
        const auto now = Clock::now(); const auto seconds = std::chrono::duration<double>(now - previous).count(); previous = now;
        const auto data = backend->take();
        if (paused) return;
        ++sequence;
        if (socket.bytesToWrite() > 1024 * 1024) return; // Sequence gap exposes discarded intervals.
        std::map<QString,CapturedApplication> grouped; quint64 lost = data.lost;
        for (const auto& delta : data.entries) {
            auto id = delta.id;
            if (!grouped.contains(id) && grouped.size() >= 2047) { id = "_overflow"; ++lost; }
            auto& item = grouped[id]; item.id = id; item.name = id == "_overflow" ? "Other applications (limit reached)" : delta.name;
            item.path = id == "_overflow" ? QString() : delta.path;
            if (delta.rx > UINT64_MAX - item.rx || delta.tx > UINT64_MAX - item.tx) { ++lost; continue; }
            item.rx += delta.rx; item.tx += delta.tx;
        }
        QJsonArray entries;
        for (const auto& [id,delta] : grouped) entries.append(QJsonObject{{"id",id},{"name",delta.name.left(256)},{"path",delta.path.left(32768)},
            {"rx",QString::number(delta.rx)},{"tx",QString::number(delta.tx)}});
        QJsonObject frame{{"epoch",epoch},{"sequence",QString::number(sequence)},{"revision",revision},{"interface",interfaceId},
            {"seconds",seconds},{"utc",QString::number(QDateTime::currentMSecsSinceEpoch())},
            {"steady",QString::number(std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count())},
            {"partial",lost > 0 || !data.error.isEmpty()},{"entries",entries}};
        const auto bytes = QJsonDocument(frame).toJson(QJsonDocument::Compact);
        if (bytes.size() <= 1024 * 1024) socket.write(bytes + '\n');
    });
    const auto result = app.exec(); timer.stop(); backend->stop(); return result;
}
}
