#include "AppSettings.h"

#include <QDir>
#include <QCoreApplication>
#include <QSettings>

AppSettings AppSettings::load()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
        QStringLiteral("TokenUsageLite"), QStringLiteral("TokenUsageLite"));

    AppSettings result;
    result.burnRate = settings.value(QStringLiteral("display/burnRate"), false).toBool();
    result.projectModels = settings.value(QStringLiteral("display/projectModels"), false).toBool();
    const int legacyPeriod = settings.value(QStringLiteral("display/period"), 0).toInt();
    result.periodIndex = settings.value(QStringLiteral("display/compactPeriod"),
        legacyPeriod == 5 ? 1 : (legacyPeriod == 6 ? 2 : 0)).toInt();
    result.viewIndex = settings.value(QStringLiteral("display/view"), 0).toInt();
    result.windowGeometry = settings.value(QStringLiteral("display/compactGeometryV2")).toByteArray();
    result.fitWholeRows = settings.value(QStringLiteral("display/fitWholeRows"), true).toBool();
    return result;
}

void AppSettings::save() const
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
        QStringLiteral("TokenUsageLite"), QStringLiteral("TokenUsageLite"));

    settings.setValue(QStringLiteral("display/burnRate"), burnRate);
    settings.setValue(QStringLiteral("display/projectModels"), projectModels);
    settings.setValue(QStringLiteral("display/compactPeriod"), periodIndex);
    settings.setValue(QStringLiteral("display/view"), viewIndex);
    settings.setValue(QStringLiteral("display/compactGeometryV2"), windowGeometry);
    settings.setValue(QStringLiteral("display/fitWholeRows"), fitWholeRows);
}

bool AppSettings::startWithWindows()
{
    QSettings startup(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
        QSettings::NativeFormat);
    return startup.contains(QStringLiteral("TokenUsageLite"));
}

void AppSettings::setStartWithWindows(bool enabled)
{
    QSettings startup(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
        QSettings::NativeFormat);
    if (enabled)
    {
        startup.setValue(QStringLiteral("TokenUsageLite"),
            QLatin1Char('"') + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) + QLatin1Char('"'));
    }
    else
    {
        startup.remove(QStringLiteral("TokenUsageLite"));
    }
}

QString AppSettings::defaultHome()
{
    const QString configured = qEnvironmentVariable("HOME").trimmed();
    if (!configured.isEmpty() && QDir::isAbsolutePath(configured))
    {
        return configured;
    }
    return QDir::homePath();
}
