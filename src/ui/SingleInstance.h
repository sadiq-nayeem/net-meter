#pragma once
#include <QLocalServer>
#include <QLockFile>
#include <QObject>
#include <memory>

namespace netmeter {
class SingleInstance : public QObject {
    Q_OBJECT
public:
    enum class Result { Primary, ActivatedExisting, Error };
    explicit SingleInstance(QString directory = {}, QObject* parent = nullptr);
    Result acquire();
    QString error() const { return error_; }
signals:
    void activationRequested();
private:
    QLocalServer server_;
    std::unique_ptr<QLockFile> lock_;
    QString error_;
    QString directory_;
};
} // namespace netmeter
