#pragma once

#include "AppSettings.h"
#include "UsageData.h"

#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QTimer>

class PricingCatalog;

class UsageEngine : public QObject
{
    Q_OBJECT

public:
    explicit UsageEngine(QObject* parent = nullptr);

public slots:
    void configure(const AppSettings& settings);
    void refresh();
    void stop();

signals:
    void snapshotReady(const UsageSnapshotPtr& snapshot);
    void busyChanged(bool busy, const QString& message);
    void scanFailed(const QString& message);

private:
    struct Activity
    {
        QByteArray fingerprint;
        bool recent = false;
    };

    void initialize();
    void smartRefresh();
    void scan();
    void finish(int exitCode, QProcess::ExitStatus status);
    void fail(const QString& message);
    bool readReports(const QJsonObject& root, const QDate& date, const QDateTime& updatedAt);
    void loadSnapshot();
    void saveSnapshot(QJsonObject root) const;
    void savePerformance(qint64 resultMs, qint64 snapshotMs, qint64 outputBytes) const;
    QString sourceContext() const;
    static QString cachePath();
    Activity sourceActivity() const;
    QStringList sourceRoots() const;
    static QString dayKey(const QDate& date);

    UsageSnapshotPtr m_snapshot;
    QProcess* m_process = nullptr;
    QTimer* m_refreshTimer = nullptr;
    QTimer* m_timeout = nullptr;
    PricingCatalog* m_pricing = nullptr;
    QByteArray m_stdout;
    QByteArray m_stderr;
    QByteArray m_lastFingerprint;
    QByteArray m_scanFingerprint;
    QByteArray m_scanTimeZone;
    QString m_scanPricingRevision;
    QDate m_scanDate;
    QElapsedTimer m_refreshClock;
    QElapsedTimer m_scanClock;
    qint64 m_sourceCheckMs = 0;
    qint64 m_scanMs = 0;
    qint64 m_snapshotLoadMs = 0;
    bool m_busy = false;
    bool m_stopping = false;
    bool m_timedOut = false;
    bool m_repricePending = false;
};
