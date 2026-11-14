#pragma once
#include "core/NetworkTypes.h"
#include <QDialog>

class QLabel;
namespace netmeter {
class SessionDialog : public QDialog {
    Q_OBJECT
public:
    explicit SessionDialog(QWidget* parent = nullptr);
    void receive(const MonitorUpdate& update, bool bits);
signals:
    void resetRequested();
private:
    QLabel* downloaded_;
    QLabel* uploaded_;
    QLabel* combined_;
    QLabel* duration_;
    QLabel* current_;
    QLabel* peaks_;
};
} // namespace netmeter
