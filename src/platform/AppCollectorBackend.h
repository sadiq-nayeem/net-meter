#pragma once
#include <QString>
#include <QVector>
#include <memory>

namespace netmeter {
struct CapturedApplication { QString id, name, path; quint64 rx = 0, tx = 0; };
struct AppCaptureData { QVector<CapturedApplication> entries; quint64 lost = 0; QString error; };
class AppCollectorBackend {
public:
    virtual ~AppCollectorBackend() = default;
    virtual bool start(quint32 interfaceIndex, qint64 userProcess) = 0;
    virtual bool selectInterface(quint32 interfaceIndex) = 0;
    virtual AppCaptureData take() = 0;
    virtual void stop() = 0;
    virtual QString error() const = 0;
    virtual bool permissionRequired() const = 0;
};
std::unique_ptr<AppCollectorBackend> makeAppCollectorBackend();
QString applicationIdentity(QString path);
int runAppCollector(int argc, char** argv);
}
