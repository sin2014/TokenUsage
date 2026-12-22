#include "PricingCatalog.h"

#include "AppSettings.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QStandardPaths>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

PricingCatalog::PricingCatalog(QObject* parent)
    : QObject(parent)
{
    m_process = new QProcess(this);
    m_process->setStandardOutputFile(QProcess::nullDevice());
#ifdef Q_OS_WIN
    m_process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* arguments)
    {
        arguments->flags |= CREATE_NO_WINDOW;
    });
#endif
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(120000);
    m_seenRevision = revision();
    connect(m_timer, &QTimer::timeout, this, &PricingCatalog::refresh);
    connect(m_timeout, &QTimer::timeout, this, [this]()
    {
        m_process->kill();
    });
    connect(m_process, &QProcess::readyReadStandardError, this, [this]()
    {
        m_error.append(m_process->readAllStandardError().left(qMax(0, 65536 - m_error.size())));
    });
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [this](int code, QProcess::ExitStatus status)
    {
        finish(code == 0 && status == QProcess::NormalExit, QString::fromUtf8(m_error).trimmed());
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart)
        {
            finish(false, m_process->errorString());
        }
    });
}

QStringList PricingCatalog::catalogFiles()
{
    return {QStringLiteral("pricing-litellm.json"), QStringLiteral("pricing-openrouter.json"),
        QStringLiteral("pricing-models-dev.json")};
}

QString PricingCatalog::configDirectory()
{
    const QString configured = qEnvironmentVariable("TOKSCALE_CONFIG_DIR");
    if (!configured.isEmpty())
    {
        return configured;
    }
#ifdef Q_OS_WIN
    // Qt 的 AppDataLocation 使用原生 Roaming 已知目录，去掉组织名和应用名。
    return QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/../../tokscale"));
#else
    const QString xdg = qEnvironmentVariable("XDG_CONFIG_HOME");
    return QDir::isAbsolutePath(xdg)
        ? xdg + QStringLiteral("/tokscale") : AppSettings::defaultHome() + QStringLiteral("/.config/tokscale");
#endif
}

QProcessEnvironment PricingCatalog::environment()
{
    QProcessEnvironment result = QProcessEnvironment::systemEnvironment();
    result.insert(QStringLiteral("TOKSCALE_CONFIG_DIR"), QDir::toNativeSeparators(configDirectory()));
    result.insert(QStringLiteral("TOKSCALE_CURSOR_SKIP_DESKTOP_IMPORT"), QStringLiteral("1"));
    for (const QString& key : {QStringLiteral("HOME"), QStringLiteral("CODEX_HOME"),
        QStringLiteral("CLAUDE_CONFIG_DIR"), QStringLiteral("XDG_DATA_HOME"), QStringLiteral("XDG_CONFIG_HOME")})
    {
        if (result.contains(key) && result.value(key).trimmed().isEmpty())
        {
            result.remove(key);
        }
    }
    return result;
}

QString PricingCatalog::revision() const
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const QString config = configDirectory();
    hash.addData(config.toUtf8());
    for (const QString& name : catalogFiles())
    {
        const QFileInfo info(config + QStringLiteral("/cache/") + name);
        hash.addData(name.toUtf8());
        hash.addData(QByteArray::number(info.size()));
        hash.addData(QByteArray::number(info.lastModified().toMSecsSinceEpoch()));
        hash.addData(QByteArray::number(info.metadataChangeTime().toMSecsSinceEpoch()));
    }
    QFile overrides(config + QStringLiteral("/custom-pricing.json"));
    if (overrides.open(QIODevice::ReadOnly))
    {
        hash.addData(overrides.readAll());
    }
    return QString::fromLatin1(hash.result().toHex());
}

bool PricingCatalog::ready() const
{
    const QString current = revision();
    if (current == m_validatedRevision)
    {
        return m_ready;
    }
    m_validatedRevision = current;
    m_ready = true;
    m_timestamps.clear();
    for (const QString& name : catalogFiles())
    {
        QFile file(configDirectory() + QStringLiteral("/cache/") + name);
        if (!file.open(QIODevice::ReadOnly))
        {
            m_ready = false;
            continue;
        }
        const QJsonObject catalog = QJsonDocument::fromJson(file.readAll()).object();
        if (!catalog.value(QStringLiteral("data")).isObject()
            || !catalog.value(QStringLiteral("timestamp")).isDouble())
        {
            m_ready = false;
            continue;
        }
        m_timestamps.append(static_cast<qint64>(catalog.value(QStringLiteral("timestamp")).toDouble() * 1000.0));
    }
    return m_ready;
}

bool PricingCatalog::fresh() const
{
    if (!ready())
    {
        return false;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (qint64 timestamp : m_timestamps)
    {
        if (timestamp > now || now - timestamp >= 60 * 60 * 1000)
        {
            return false;
        }
    }
    return true;
}

void PricingCatalog::start()
{
    refresh();
}

void PricingCatalog::setScanActive(bool active)
{
    m_scanActive = active;
    if (!active && m_refreshDeferred && !m_stopping)
    {
        m_refreshDeferred = false;
        m_timer->start(0);
    }
}

void PricingCatalog::refresh()
{
    if (m_stopping || m_process->state() != QProcess::NotRunning)
    {
        return;
    }
    const QString current = revision();
    if (current != m_seenRevision)
    {
        m_seenRevision = current;
        emit changed();
    }
    if (m_scanActive)
    {
        // changed 的同步订阅者也可能启动扫描；统一在通知后决定是否延后下载。
        m_refreshDeferred = true;
        return;
    }
    if (fresh())
    {
        m_timer->start(60000);
        return;
    }
    m_error.clear();
    m_process->setProcessEnvironment(environment());
    m_process->setWorkingDirectory(QCoreApplication::applicationDirPath());
    m_timeout->start();
    // 与原版一致，只由独立进程下载公开价格目录，统计扫描继续保持离线。
    m_process->start(QCoreApplication::applicationDirPath() + QStringLiteral("/engine/tokscale.exe"),
        {QStringLiteral("pricing"), QStringLiteral("refresh"), QStringLiteral("--json"), QStringLiteral("--no-spinner")});
}

void PricingCatalog::finish(bool success, const QString& error)
{
    m_timeout->stop();
    if (m_stopping)
    {
        return;
    }
    const QString current = revision();
    if (current != m_seenRevision)
    {
        m_seenRevision = current;
        emit changed();
    }
    m_failures = success ? 0 : m_failures + 1;
    if (!success && !ready())
    {
        emit unavailable(QString::fromUtf8(u8"价格目录未就绪，美元暂不可用，Token 统计仍可查看。%1")
            .arg(error.left(600)));
    }
    const int retry = qMin(30 * 60 * 1000, 5 * 60 * 1000 * (1 << qMin(qMax(0, m_failures - 1), 3)));
    m_timer->start(m_failures > 0
        ? qRound(retry * (1.0 + QRandomGenerator::global()->generateDouble() * 0.2)) : 60000);
}

void PricingCatalog::stop()
{
    m_stopping = true;
    m_timer->stop();
    m_timeout->stop();
    if (m_process->state() != QProcess::NotRunning)
    {
        m_process->kill();
        m_process->waitForFinished(3000);
    }
}
