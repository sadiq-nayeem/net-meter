#include "Theme.h"
#include <QApplication>
#include <QStyleHints>

namespace netmeter {
void applyApplicationTheme(Theme theme, const QPalette& systemPalette) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QGuiApplication::styleHints()->setColorScheme(theme == Theme::System ? Qt::ColorScheme::Unknown
        : theme == Theme::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
#endif
    bool dark = theme == Theme::Dark;
    if (theme == Theme::System) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        const auto scheme = QGuiApplication::styleHints()->colorScheme();
        dark = scheme == Qt::ColorScheme::Dark
            || (scheme == Qt::ColorScheme::Unknown && systemPalette.color(QPalette::Window).lightness() < 128);
#else
        dark = systemPalette.color(QPalette::Window).lightness() < 128;
#endif
    }
    // Define both palettes: the startup system palette may itself be dark.
    QPalette palette = systemPalette;
    palette.setColor(QPalette::Window, QColor(dark ? "#202833" : "#F4F7FA"));
    palette.setColor(QPalette::WindowText, QColor(dark ? "#EEF3F8" : "#1D2A38"));
    palette.setColor(QPalette::Base, QColor(dark ? "#18212B" : "#FFFFFF"));
    palette.setColor(QPalette::AlternateBase, QColor(dark ? "#283440" : "#EAF0F6"));
    palette.setColor(QPalette::Text, QColor(dark ? "#EEF3F8" : "#1D2A38"));
    palette.setColor(QPalette::Button, QColor(dark ? "#303D4B" : "#E6EDF4"));
    palette.setColor(QPalette::ButtonText, QColor(dark ? "#EEF3F8" : "#1D2A38"));
    palette.setColor(QPalette::Highlight, QColor("#2879AC"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::ToolTipBase, QColor(dark ? "#303D4B" : "#FFFFFF"));
    palette.setColor(QPalette::ToolTipText, QColor(dark ? "#EEF3F8" : "#1D2A38"));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(dark ? "#8795A5" : "#68798A"));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(dark ? "#8795A5" : "#68798A"));
    qApp->setPalette(palette);
}
} // namespace netmeter
