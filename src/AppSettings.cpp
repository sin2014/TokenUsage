#include "AppSettings.h"

#include <QDir>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

AppSettings AppSettings::load()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
        QStringLiteral("TokenUsage"), QStringLiteral("TokenUsage"));

    AppSettings result;
    result.burnRate = settings.value(QStringLiteral("display/burnRate"), false).toBool();
    result.windowGeometry = settings.value(QStringLiteral("display/compactGeometryV3")).toByteArray();
    return result;
}

void AppSettings::save() const
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
        QStringLiteral("TokenUsage"), QStringLiteral("TokenUsage"));

    settings.setValue(QStringLiteral("display/burnRate"), burnRate);
    settings.setValue(QStringLiteral("display/compactGeometryV3"), windowGeometry);
}

void AppSettings::migrateLegacyData()
{
    const QString legacyName = QStringLiteral("TokenUsageLite");
    for (const QString& application : {QStringLiteral("TokenUsage"), QStringLiteral("ProjectRoots")})
    {
        const QString legacyApplication = application == QStringLiteral("TokenUsage") ? legacyName : application;
        QSettings legacy(QSettings::IniFormat, QSettings::UserScope, legacyName, legacyApplication);
        QSettings current(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("TokenUsage"), application);
        // 已有的新配置优先，旧配置及其项目映射只在首次改名时迁移。
        if (QFileInfo::exists(legacy.fileName()) && !QFileInfo::exists(current.fileName()))
        {
            const QStringList keys = legacy.allKeys();
            for (const QString& key : keys)
            {
                current.setValue(key, legacy.value(key));
            }
            current.sync();
        }
    }

    const QString currentData = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QString legacyData = QDir::cleanPath(currentData + QStringLiteral("/../../")
        + legacyName + QLatin1Char('/') + legacyName);
    for (const QString& name : {QStringLiteral("last-usage.json"), QStringLiteral("last-refresh-performance.json")})
    {
        const QString destination = currentData + QLatin1Char('/') + name;
        const QString source = legacyData + QLatin1Char('/') + name;
        if (QFileInfo::exists(source) && !QFileInfo::exists(destination))
        {
            QDir().mkpath(currentData);
            QFile::copy(source, destination);
        }
    }

    QSettings startup(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
        QSettings::NativeFormat);
    if (startup.contains(legacyName))
    {
        // 只延续已经开启的自启，不替用户额外开启；新名称的启动项保持优先。
        if (!startup.contains(QStringLiteral("TokenUsage")))
        {
            setStartWithWindows(true);
        }
        startup.remove(legacyName);
    }
}

bool AppSettings::startWithWindows()
{
    QSettings startup(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
        QSettings::NativeFormat);
    return startup.contains(QStringLiteral("TokenUsage"));
}

void AppSettings::setStartWithWindows(bool enabled)
{
    QSettings startup(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
        QSettings::NativeFormat);
    if (enabled)
    {
        startup.setValue(QStringLiteral("TokenUsage"),
            QLatin1Char('"') + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) + QLatin1Char('"'));
    }
    else
    {
        startup.remove(QStringLiteral("TokenUsage"));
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
