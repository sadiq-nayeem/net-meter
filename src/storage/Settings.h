#pragma once
#include <QColor>
#include <QByteArray>
#include <QRect>
#include <QSettings>
#include <QString>
#include <array>

namespace netmeter {
enum class DisplayMode { Graph, Mini, Vertical };
enum class Theme { System, Dark, Light };
struct AppSettings {
    QString adapterId;
    int intervalMs = 1000;
    bool bits = false;
    DisplayMode mode = DisplayMode::Graph;
    Theme theme = Theme::System;
    QColor downloadColor{"#55B6F7"};
    QColor uploadColor{"#66D6A3"};
    double opacity = 0.96;
    double fontScale = 1.0;
    double fixedScaleBps = 0;
    bool alwaysOnTop = false;
    bool positionLocked = false;
    bool clickThrough = false;
    bool trayOnly = false;
    bool hideOnClose = true;
    bool autostart = false;
    bool historyEnabled = true;
    int historyRetentionDays = 365;
    QRect geometry;
    QByteArray statisticsGeometry;
    QSize statisticsSize{960, 650};
    std::array<QSize, 3> sizes{QSize(350, 210), QSize(350, 58), QSize(240, 110)};

    static AppSettings load(QSettings& settings);
    void save(QSettings& settings) const;
};
} // namespace netmeter
