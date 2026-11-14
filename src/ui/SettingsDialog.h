#pragma once
#include "core/NetworkTypes.h"
#include "storage/Settings.h"
#include <QDialog>

class QCheckBox;
class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
namespace netmeter {
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    SettingsDialog(const AppSettings& settings, const std::vector<NetworkAdapter>& adapters, bool trayAvailable,
                   QWidget* parent = nullptr);
    AppSettings result() const;
private:
    AppSettings original_;
    QComboBox* adapter_;
    QComboBox* mode_;
    QComboBox* theme_;
    QSpinBox* interval_;
    QDoubleSpinBox* opacity_;
    QDoubleSpinBox* fontScale_;
    QDoubleSpinBox* fixedScale_;
    QCheckBox* bits_;
    QCheckBox* topmost_;
    QCheckBox* locked_;
    QCheckBox* clickThrough_;
    QCheckBox* trayOnly_;
    QCheckBox* hideOnClose_;
    QCheckBox* autostart_;
    QColor downloadColor_;
    QColor uploadColor_;
};
} // namespace netmeter
