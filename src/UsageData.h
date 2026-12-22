#pragma once

#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QMetaType>
#include <QSettings>
#include <QSharedPointer>
#include <QString>
#include <QStringList>
#include <QVector>

struct UsageTotals
{
    qint64 input = 0;
    qint64 output = 0;
    qint64 cacheRead = 0;
    qint64 cacheWrite = 0;
    qint64 reasoning = 0;
    qint64 total = 0;
    qint64 messages = 0;
    qint64 unpriced = 0;
    qint64 timedOutput = 0;
    qint64 timedTokens = 0;
    qint64 durationMs = 0;
    double costUsd = 0.0;

    void add(const UsageTotals& other);
    void subtract(const UsageTotals& other);
    static UsageTotals fromJson(const QJsonObject& object, const QString& client);
    static double firstNumber(const QJsonObject& object, const QStringList& keys);
};

struct UsageEntry
{
    QString client;
    QString model;
    QString session;
    QString title;
    QString project;
    QString projectLabel;
    QString projectPath;
    QDateTime startedAt;
    QDateTime lastUsedAt;
    UsageTotals usage;

    QString key() const;
    static UsageEntry fromJson(const QJsonObject& object);
};

class UsageProjectResolver
{
public:
    UsageProjectResolver();
    QString resolve(const QString& path);

private:
    QString resolveUncached(const QString& normalized);
    QSettings m_remembered;
    QMap<QString, QString> m_roots;
};

struct UsageReport
{
    QMap<QString, UsageEntry> entries;

    UsageTotals totals(const QString& client = QString()) const;
    int sessionCount(const QString& client = QString()) const;
    void add(const UsageReport& other);
    void replaceToday(const UsageReport& previous, const UsageReport& current);
    static UsageReport fromJson(const QJsonObject& object);
    static UsageReport fromJson(const QJsonObject& object, UsageProjectResolver& projects);
    static QString resolveProjectRoot(const QString& path);
};

struct UsageSnapshot
{
    QDate date;
    QDateTime updatedAt;
    QString pricingRevision;
    bool pricingAvailable = false;
    QMap<QString, UsageReport> periods;
    QMap<QDate, UsageReport> days;
};

using UsageSnapshotPtr = QSharedPointer<UsageSnapshot>;
Q_DECLARE_METATYPE(UsageSnapshotPtr)

struct UsageTableRow
{
    QString key;
    QString label;
    QString detail;
    QString icon;
    QColor color;
    UsageTotals usage;
    QMap<QString, UsageTotals> tools;
    QMap<QString, UsageTotals> models;
};
