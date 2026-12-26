#include "Appearance.h"

#include <QGuiApplication>
#include <QPalette>
#include <QSettings>
#include <QStyleHints>

namespace glance {

Appearance::Appearance()
{
    const int saved = QSettings().value(QStringLiteral("appearance/mode"), 0).toInt();
    if (saved == Light || saved == Dark)
        mode_ = saved;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(qGuiApp->styleHints(), &QStyleHints::colorSchemeChanged, this, &Appearance::changed);
#else
    connect(qGuiApp, &QGuiApplication::paletteChanged, this, &Appearance::changed);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, &Appearance::changed);
#endif
}

bool Appearance::dark() const
{
    if (mode_ != System)
        return mode_ == Dark;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const auto scheme = qGuiApp->styleHints()->colorScheme();
    if (scheme != Qt::ColorScheme::Unknown)
        return scheme == Qt::ColorScheme::Dark;
#endif
#ifdef Q_OS_WIN
    const QSettings theme(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
                          QSettings::NativeFormat);
    return theme.value(QStringLiteral("AppsUseLightTheme"), 1).toInt() == 0;
#else
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
#endif
}

void Appearance::setMode(int mode)
{
    if (mode == mode_ || mode < System || mode > Dark)
        return;
    mode_ = mode;
    QSettings().setValue(QStringLiteral("appearance/mode"), mode);
    emit changed();
}

}
