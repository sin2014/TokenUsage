#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QStringList>

struct AppSettings
{
    bool burnRate = false;
    int periodIndex = 2;
    int viewIndex = 1;
    QByteArray windowGeometry;

    static AppSettings load();
    static void migrateLegacyData();
    void save() const;
    static QString defaultHome();
    static bool startWithWindows();
    static void setStartWithWindows(bool enabled);
};

Q_DECLARE_METATYPE(AppSettings)
