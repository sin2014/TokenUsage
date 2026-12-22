#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QStringList>

struct AppSettings
{
    bool burnRate = false;
    bool projectModels = false;
    bool fitWholeRows = true;
    int periodIndex = 0;
    int viewIndex = 0;
    QByteArray windowGeometry;

    static AppSettings load();
    void save() const;
    static QString defaultHome();
    static bool startWithWindows();
    static void setStartWithWindows(bool enabled);
};

Q_DECLARE_METATYPE(AppSettings)
