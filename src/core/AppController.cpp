#include "AppController.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QProcess>
#include <QRandomGenerator>
#include <QUuid>
#include <cmath>
#include <cstring>
#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#else
#include <sys/socket.h>
#include <unistd.h>
#endif
namespace netmeter {
AppController::AppController(QObject* parent) : QObject(parent) {
    timeout_.setSingleShot(true);
    connect(&timeout_, &QTimer::timeout, this, [this] { fail("The per-app collector did not start. Permission may have been declined."); });
    stale_.setInterval(1000); stale_.start();
    connect(&stale_, &QTimer::timeout, this, [this] {
        if (active_ && authenticated_ && !paused_ && lastFrame_ != TimePoint{} && Clock::now() - lastFrame_ > std::chrono::seconds(5)) {
            accounting_.invalidateRates(); status_ = "Per-app samples are delayed; current rates are unavailable."; emit changed();
        }
    });
    connect(&server_, &QLocalServer::newConnection, this, [this] {
        auto* candidate = server_.nextPendingConnection();
        bool allowed=false;
#ifdef Q_OS_WIN
        ULONG client=0;
        allowed=GetNamedPipeClientProcessId(reinterpret_cast<HANDLE>(candidate->socketDescriptor()),&client) && qint64(client)==helperPid_;
#else
        struct ucred peer{};socklen_t length=sizeof(peer);
        allowed=getsockopt(int(candidate->socketDescriptor()),SOL_SOCKET,SO_PEERCRED,&peer,&length)==0 && (peer.uid==getuid() || peer.uid==0);
#endif
        if(!allowed){candidate->abort();candidate->deleteLater();return;}
        if (socket_) { candidate->abort(); candidate->deleteLater(); return; }
        socket_ = candidate; socket_->setReadBufferSize(2 * 1024 * 1024);
        connect(socket_, &QLocalSocket::readyRead, this, &AppController::read);
        connect(socket_, &QLocalSocket::disconnected, this, [this,candidate] {
            if (socket_ != candidate) return;
            socket_ = nullptr; candidate->deleteLater();
            if (active_ && !restarting_) fail("Per-app collector stopped. Start it again to resume; missing data was not estimated.");
        });
    });
}
AppController::~AppController() { stop(); }
void AppController::fail(QString message) { stop(); status_ = std::move(message); emit changed(); }
void AppController::start() { if (!active_) { active_ = true; launch(false); } }
void AppController::stop() {
    active_ = false; timeout_.stop(); authenticated_ = false;
    if (socket_) { auto* old = socket_; socket_ = nullptr; old->disconnect(this); old->abort(); old->deleteLater(); }
    server_.close(); accounting_.invalidateRates();
    status_ = "Per-app collection is off. Saved app history remains available."; emit changed();
}
void AppController::launch(bool elevated) {
    restarting_ = true;
    if (socket_) { auto* old = socket_; socket_ = nullptr; old->disconnect(this); old->abort(); old->deleteLater(); }
    server_.close(); authenticated_ = false; elevated_ = elevated;
    QByteArray random(32, '\0');
    for (int n = 0; n < random.size(); n += 4) { const auto value = QRandomGenerator::system()->generate(); std::memcpy(random.data()+n,&value,4); }
    secret_ = QString::fromLatin1(random.toHex());
    server_.setSocketOptions(QLocalServer::WorldAccessOption);
    server_.setMaxPendingConnections(2);
    if (!server_.listen("NetMeterApps-" + QUuid::createUuid().toString(QUuid::WithoutBraces))) { restarting_ = false; fail(server_.errorString()); return; }
    auto program = QCoreApplication::applicationFilePath();
#ifndef Q_OS_WIN
    if (elevated && !qEnvironmentVariable("APPIMAGE").isEmpty()) program = qEnvironmentVariable("APPIMAGE");
#endif
    QStringList args{"--app-collector", server_.fullServerName(), secret_};
    bool launched = false;
    if (!elevated) launched = QProcess::startDetached(program, args,QString(),&helperPid_);
    else {
#ifdef Q_OS_WIN
        const auto parameters = QString("--app-collector \"%1\" %2").arg(server_.fullServerName(),secret_).toStdWString();
        const auto executable = program.toStdWString();
        SHELLEXECUTEINFOW info{}; info.cbSize = sizeof(info); info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        info.lpVerb = L"runas"; info.lpFile = executable.c_str(); info.lpParameters = parameters.c_str(); info.nShow = SW_HIDE;
        launched = ShellExecuteExW(&info); if (info.hProcess) {helperPid_=GetProcessId(info.hProcess);CloseHandle(info.hProcess);}
#else
        args.prepend(program); launched = QProcess::startDetached("pkexec", args);
#endif
    }
    restarting_ = false;
    if (!launched) { fail("Could not launch per-app accounting. On Linux install polkit/pkexec; on Windows allow the administrator prompt."); return; }
    status_ = elevated ? "Waiting for permission to start per-app accounting…" : "Starting per-app accounting…";
    timeout_.start(90000); emit changed();
}
void AppController::configure(QString id, quint32 index, bool paused) {
    if (id == interface_ && index == index_ && paused == paused_) return;
    interface_ = std::move(id); index_ = index; paused_ = paused; ++revision_;
    accounting_.invalidateRates(); if (authenticated_) sendConfiguration(); emit changed();
}
void AppController::sendConfiguration() {
    if (!socket_) return;
    const QJsonObject config{{"auth",secret_},{"interface",interface_},{"index",double(index_)},{"paused",paused_ || !index_},{"revision",revision_}};
    socket_->write(QJsonDocument(config).toJson(QJsonDocument::Compact) + '\n');
}
void AppController::read() {
    if (!socket_) return;
    if (socket_->bytesAvailable() > 1024 * 1024) { fail("Collector message exceeded the safety limit."); return; }
    while (socket_ && socket_->canReadLine()) {
        const auto object = QJsonDocument::fromJson(socket_->readLine()).object();
        if (!authenticated_) {
            if (object.value("hello").toString() != secret_) { fail("Collector authentication failed."); return; }
            authenticated_ = true; timeout_.stop(); sendConfiguration(); continue;
        }
        if (object.contains("error")) {
            if (object.value("permission").toBool() && !elevated_) { launch(true); return; }
            fail(object.value("error").toString()); return;
        }
        if (object.value("ready").toBool()) { status_ = paused_ || !index_ ? "Per-app collection paused / waiting for an interface." : "Collecting app metadata for the selected interface."; emit changed(); continue; }
        if (object.value("revision").toInt(-1) != revision_ || object.value("interface").toString() != interface_ || paused_ || !index_) continue;
        bool okSeq=false, okUtc=false, okTime=false;
        AppFrame frame; frame.epoch = object.value("epoch").toString().toStdString();
        frame.interfaceId = interface_.toStdString(); frame.sequence = object.value("sequence").toString().toULongLong(&okSeq);
        frame.seconds = object.value("seconds").toDouble(-1); frame.partial = object.value("partial").toBool(true);
        frame.clockAdjusted = object.value("clockAdjusted").toBool();
        const auto utc = object.value("utc").toString().toLongLong(&okUtc);
        const auto ns = object.value("steady").toString().toLongLong(&okTime);
        frame.timestamp = TimePoint(std::chrono::duration_cast<Clock::duration>(std::chrono::nanoseconds(ns)));
        frame.utc = std::chrono::system_clock::time_point(std::chrono::milliseconds(utc));
        const auto entries = object.value("entries").toArray();
        if (!okSeq || !okUtc || !okTime || entries.size() > 2048 || std::abs(std::chrono::duration<double>(Clock::now()-frame.timestamp).count()) > 5) {
            accounting_.invalidateRates(); status_ = "Discarded stale or invalid per-app data."; emit changed(); continue;
        }
        bool valid = true;
        for (const auto& item : entries) {
            const auto row = item.toObject(); bool rxOk=false,txOk=false;
            AppDelta delta{row.value("id").toString().toStdString(),row.value("name").toString().toStdString(),row.value("path").toString().toStdString(),
                row.value("rx").toString().toULongLong(&rxOk), row.value("tx").toString().toULongLong(&txOk)};
            if (!rxOk || !txOk || delta.id.size() > 256 || delta.name.size() > 1024 || delta.path.size() > 131072) { valid = false; break; }
            frame.entries.push_back(std::move(delta));
        }
        if (!valid) { fail("Invalid per-app accounting data."); return; }
        if (accounting_.consume(frame)) { lastFrame_ = Clock::now(); status_ = "Collecting app metadata for the selected interface."; emit accepted(frame); }
        emit changed();
    }
}
void AppController::resetSession() { accounting_.reset(); ++revision_; if(authenticated_)sendConfiguration(); emit changed(); }
}
