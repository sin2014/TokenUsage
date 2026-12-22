#pragma once

#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>
#include <QVector>

class PricingCatalog : public QObject
{
    Q_OBJECT

public:
    explicit PricingCatalog(QObject* parent = nullptr);
    void start();
    void stop();
    void setScanActive(bool active);
    QString revision() const;
    bool ready() const;
    static QString configDirectory();
    static QProcessEnvironment environment();

signals:
    void changed();
    void unavailable(const QString& message);

private:
    void refresh();
    void finish(bool success, const QString& error);
    bool fresh() const;
    static QStringList catalogFiles();

    QProcess* m_process = nullptr;
    QTimer* m_timer = nullptr;
    QTimer* m_timeout = nullptr;
    QString m_seenRevision;
    QByteArray m_error;
    mutable QString m_validatedRevision;
    mutable QVector<qint64> m_timestamps;
    mutable bool m_ready = false;
    int m_failures = 0;
    bool m_stopping = false;
    bool m_scanActive = false;
    bool m_refreshDeferred = false;
};
