#include "UsageEngine.h"
#include "PricingCatalog.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimeZone>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

UsageEngine::UsageEngine(QObject* parent)
    : QObject(parent)
{
}

void UsageEngine::initialize()
{
    if (m_process)
    {
        return;
    }
    m_process = new QProcess(this);
#ifdef Q_OS_WIN
    m_process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* arguments)
    {
        arguments->flags |= CREATE_NO_WINDOW;
    });
#endif
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setInterval(10 * 60 * 1000);
    m_refreshTimer->setTimerType(Qt::PreciseTimer);
    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(180000);
    m_pricing = new PricingCatalog(this);
    connect(m_pricing, &PricingCatalog::changed, this, [this]()
    {
        if (!m_snapshot)
        {
            return;
        }
        if (m_busy)
        {
            m_repricePending = m_repricePending || m_scanPricingRevision != m_pricing->revision();
        }
        else if (m_snapshot->pricingRevision != m_pricing->revision())
        {
            refresh();
        }
    });
    connect(m_pricing, &PricingCatalog::unavailable, this, &UsageEngine::scanFailed);
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]()
    {
        m_stdout.append(m_process->readAllStandardOutput());
    });
    connect(m_process, &QProcess::readyReadStandardError, this, [this]()
    {
        const QByteArray text = m_process->readAllStandardError();
        m_stderr.append(text.left(qMax(0, 65536 - m_stderr.size())));
    });
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, &UsageEngine::finish);
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart)
        {
            fail(QString::fromUtf8(u8"无法启动统计核心：%1").arg(m_process->errorString()));
        }
    });
    connect(m_refreshTimer, &QTimer::timeout, this, &UsageEngine::smartRefresh);
    connect(m_timeout, &QTimer::timeout, this, [this]()
    {
        m_timedOut = true;
        m_process->kill();
    });
}

void UsageEngine::configure(const AppSettings&)
{
    initialize();
    QElapsedTimer clock;
    clock.start();
    loadSnapshot();
    m_snapshotLoadMs = clock.elapsed();
    m_refreshTimer->start();
    refresh();
    m_pricing->start();
}

QStringList UsageEngine::sourceRoots() const
{
    const QString home = AppSettings::defaultHome();
    const QString claudeOverride = qEnvironmentVariable("CLAUDE_CONFIG_DIR").trimmed();
    const QString codexOverride = qEnvironmentVariable("CODEX_HOME").trimmed();
    const QString xdgOverride = qEnvironmentVariable("XDG_DATA_HOME").trimmed();
    const QString claude = claudeOverride.isEmpty() ? home + QStringLiteral("/.claude") : claudeOverride;
    const QString codex = codexOverride.isEmpty() ? home + QStringLiteral("/.codex") : codexOverride;
    const QString xdg = xdgOverride.isEmpty() ? home + QStringLiteral("/.local/share") : xdgOverride;
    QStringList roots{
        claude + QStringLiteral("/projects"), claude + QStringLiteral("/transcripts"),
        codex + QStringLiteral("/sessions"), codex + QStringLiteral("/archived_sessions"),
        xdg + QStringLiteral("/opencode")
    };
    for (const QString& app : {
        QStringLiteral("Library/Application Support/Claude"),
        QStringLiteral("AppData/Roaming/Claude"), QStringLiteral(".config/Claude")})
    {
        const QString desktop = home + QLatin1Char('/') + app;
        roots << desktop + QStringLiteral("/claude-code-sessions")
            << desktop + QStringLiteral("/local-agent-mode-sessions")
            << desktop + QStringLiteral("/IndexedDB/https_claude.ai_0.indexeddb.leveldb")
            << desktop + QStringLiteral("/IndexedDB/https_claude.ai_0.indexeddb.blob");
    }
    const QString headless = qEnvironmentVariable("TOKSCALE_HEADLESS_DIR").trimmed();
    if (headless.isEmpty())
    {
        roots << home + QStringLiteral("/.config/tokscale/headless/codex")
            << home + QStringLiteral("/Library/Application Support/tokscale/headless/codex");
    }
    else
    {
        roots << headless + QStringLiteral("/codex");
    }
    const QString extras = qEnvironmentVariable("TOKSCALE_EXTRA_DIRS");
    for (const QString& entry : extras.split(QLatin1Char(','), QString::SkipEmptyParts))
    {
        const int separator = entry.indexOf(QLatin1Char(':'));
        const QString client = entry.left(separator).trimmed();
        if (separator > 0 && (client == QStringLiteral("claude") || client == QStringLiteral("codex")
            || client == QStringLiteral("opencode")))
        {
            roots.append(entry.mid(separator + 1).trimmed());
        }
    }
    roots.removeDuplicates();
    return roots;
}

UsageEngine::Activity UsageEngine::sourceActivity() const
{
    QMap<QString, QByteArray> files;
    const qint64 threshold = QDateTime::currentMSecsSinceEpoch() - 10 * 60 * 1000;
    Activity result;
    for (const QString& root : sourceRoots())
    {
        QDirIterator iterator(root, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot,
            QDirIterator::Subdirectories);
        while (iterator.hasNext())
        {
            iterator.next();
            const QFileInfo file = iterator.fileInfo();
            const QString name = file.fileName().toLower();
            const bool desktopCache = root.contains(QStringLiteral(".indexeddb."));
            const bool relevant = desktopCache || name.endsWith(QStringLiteral(".jsonl"))
                || name.endsWith(QStringLiteral(".jsonl.zst"))
                || name.endsWith(QStringLiteral(".json"))
                || name.endsWith(QStringLiteral(".db"))
                || name.endsWith(QStringLiteral(".db-wal"));
            if (!relevant)
            {
                continue;
            }
            const qint64 modified = file.lastModified().toMSecsSinceEpoch();
            result.recent = result.recent || modified >= threshold;
            files.insert(file.absoluteFilePath(),
                QByteArray::number(file.size()) + ':' + QByteArray::number(modified));
        }
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (auto iterator = files.cbegin(); iterator != files.cend(); ++iterator)
    {
        hash.addData(iterator.key().toUtf8());
        hash.addData("\0", 1);
        hash.addData(iterator.value());
        hash.addData("\0", 1);
    }
    result.fingerprint = hash.result();
    return result;
}

void UsageEngine::smartRefresh()
{
    if (m_stopping || m_busy)
    {
        return;
    }
    m_refreshClock.start();
    const Activity activity = sourceActivity();
    m_sourceCheckMs = m_refreshClock.elapsed();
    const bool changed = m_lastFingerprint.isEmpty()
        ? activity.recent : activity.fingerprint != m_lastFingerprint;
    if (changed)
    {
        m_scanFingerprint = activity.fingerprint;
        scan();
    }
    else
    {
        if (m_lastFingerprint.isEmpty())
        {
            m_lastFingerprint = activity.fingerprint;
        }
        emit busyChanged(false, m_snapshot
            ? QString::fromUtf8(u8"上次统计 %1 · 无新活动，未重新采集")
                .arg(m_snapshot->updatedAt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")))
            : QString::fromUtf8(u8"智能统计 · 每10分钟检查 · 没有新的工具活动，暂不采集"));
    }
}

void UsageEngine::refresh()
{
    if (m_stopping || m_busy)
    {
        return;
    }
    m_refreshClock.start();
    m_scanFingerprint = sourceActivity().fingerprint;
    m_sourceCheckMs = m_refreshClock.elapsed();
    scan();
}

QString UsageEngine::dayKey(const QDate& date)
{
    return date.toString(QStringLiteral("yyyy-MM-dd"));
}

void UsageEngine::scan()
{
    const QString executable = QCoreApplication::applicationDirPath() + QStringLiteral("/engine/tokscale.exe");
    if (!QFileInfo::exists(executable))
    {
        emit scanFailed(QString::fromUtf8(u8"缺少 engine/tokscale.exe，请保留完整解压目录。"));
        return;
    }
    m_scanDate = QDate::currentDate();
    m_scanTimeZone = QTimeZone::systemTimeZoneId();
    m_scanPricingRevision = m_pricing->revision();
    m_repricePending = false;
    const QString today = dayKey(m_scanDate);
    const QVector<QPair<QString, QDate>> ranges{
        {QStringLiteral("today"), m_scanDate},
        {QStringLiteral("month"), QDate(m_scanDate.year(), m_scanDate.month(), 1)}
    };
    QStringList arguments{
        QStringLiteral("--offline"), QStringLiteral("--bucket-timezone"),
        QString::fromUtf8(m_scanTimeZone),
        QStringLiteral("--json"), QStringLiteral("--no-spinner"),
        QStringLiteral("--client"), QStringLiteral("claude,codex,opencode"),
        QStringLiteral("--group-by"), QStringLiteral("client,workspace,session,model")
    };
    for (const auto& range : ranges)
    {
        arguments << QStringLiteral("--window")
            << QStringLiteral("%1:%2:%3").arg(range.first, dayKey(range.second), today);
    }
    arguments << QStringLiteral("--window") << QStringLiteral("allTime:2024-01-01:");
    const QString config = PricingCatalog::configDirectory();
    if (!QDir().mkpath(config))
    {
        emit scanFailed(QString::fromUtf8(u8"无法创建本地统计缓存目录：%1").arg(config));
        return;
    }
    m_process->setProcessEnvironment(PricingCatalog::environment());
    m_process->setWorkingDirectory(QCoreApplication::applicationDirPath());
    m_stdout.clear();
    m_stderr.clear();
    m_timedOut = false;
    m_busy = true;
    m_pricing->setScanActive(true);
    emit busyChanged(true, QString::fromUtf8(u8"正在统计本地用量…"));
    m_timeout->start();
    m_scanClock.start();
    m_process->start(executable, arguments);
}

void UsageEngine::finish(int exitCode, QProcess::ExitStatus status)
{
    m_timeout->stop();
    if (m_stopping || !m_busy)
    {
        return;
    }
    m_scanMs = m_scanClock.elapsed();
    m_stdout.append(m_process->readAllStandardOutput());
    m_stderr.append(m_process->readAllStandardError().left(qMax(0, 65536 - m_stderr.size())));
    if (m_timedOut)
    {
        fail(QString::fromUtf8(u8"本次统计超过3分钟，已停止；上次成功的数据仍然保留。"));
        return;
    }
    if (exitCode != 0 || status != QProcess::NormalExit)
    {
        fail(QString::fromUtf8(u8"统计失败（%1）：%2")
            .arg(exitCode).arg(QString::fromUtf8(m_stderr).trimmed().left(1600)));
        return;
    }
    QElapsedTimer clock;
    clock.start();
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(m_stdout, &parseError);
    QJsonObject root = document.object();
    if (parseError.error != QJsonParseError::NoError
        || root.value(QStringLiteral("schemaVersion")).toInt() != 1)
    {
        fail(QString::fromUtf8(u8"统计核心返回的数据格式无法读取。"));
        return;
    }
    if (m_scanPricingRevision != m_pricing->revision())
    {
        m_busy = false;
        refresh();
        return;
    }
    root.insert(QStringLiteral("litePricingRevision"), m_scanPricingRevision);
    if (!readReports(root, m_scanDate, QDateTime::currentDateTime()))
    {
        fail(QString::fromUtf8(u8"统计结果缺少必要时间范围，保留上次成功的数据。"));
        return;
    }
    m_lastFingerprint = m_scanFingerprint;
    const qint64 resultMs = clock.restart();
    saveSnapshot(root);
    const qint64 snapshotMs = clock.elapsed();
    const qint64 outputBytes = m_stdout.size();
    m_busy = false;
    m_stdout.clear();
    m_stderr.clear();
    emit snapshotReady(m_snapshot);
    emit busyChanged(false, QString::fromUtf8(u8"更新于 %1")
        .arg(m_snapshot->updatedAt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
    savePerformance(resultMs, snapshotMs, outputBytes);
    if (m_repricePending)
    {
        refresh();
    }
    m_pricing->setScanActive(m_busy);
}

bool UsageEngine::readReports(const QJsonObject& root, const QDate& date, const QDateTime& updatedAt)
{
    const QJsonObject windows = root.value(QStringLiteral("windows")).toObject();
    UsageSnapshotPtr snapshot(new UsageSnapshot);
    snapshot->date = date;
    UsageProjectResolver projects;
    for (const QString& period : {
        QStringLiteral("today"), QStringLiteral("month"), QStringLiteral("allTime")})
    {
        const QJsonObject report = windows.value(period).toObject();
        if (!report.value(QStringLiteral("entries")).isArray())
        {
            return false;
        }
        snapshot->periods.insert(period, UsageReport::fromJson(report, projects));
    }
    snapshot->updatedAt = updatedAt;
    snapshot->pricingRevision = root.value(QStringLiteral("litePricingRevision")).toString();
    snapshot->pricingAvailable = m_pricing->ready()
        && snapshot->pricingRevision == m_pricing->revision();
    m_snapshot = snapshot;
    return true;
}

QString UsageEngine::cachePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + QStringLiteral("/last-usage.json");
}

QString UsageEngine::sourceContext() const
{
    const QString value = sourceRoots().join(QLatin1Char('\n'))
        + QLatin1Char('\n') + qEnvironmentVariable("TOKSCALE_EXTRA_DIRS")
        + QLatin1Char('\n') + QString::fromUtf8(QTimeZone::systemTimeZoneId());
    return QString::fromLatin1(QCryptographicHash::hash(value.toUtf8(), QCryptographicHash::Sha256).toHex());
}

void UsageEngine::loadSnapshot()
{
    QFile file(cachePath());
    if (!file.open(QIODevice::ReadOnly))
    {
        return;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    const QDate date = QDate::fromString(root.value(QStringLiteral("liteDate")).toString(), Qt::ISODate);
    const QDateTime updatedAt = QDateTime::fromString(
        root.value(QStringLiteral("liteUpdatedAt")).toString(), Qt::ISODateWithMs);
    if (root.value(QStringLiteral("schemaVersion")).toInt() != 1
        || root.value(QStringLiteral("liteSourceContext")).toString() != sourceContext()
        || !date.isValid() || !updatedAt.isValid() || !readReports(root, date, updatedAt))
    {
        return;
    }
    m_lastFingerprint = QByteArray::fromHex(root.value(QStringLiteral("liteFingerprint")).toString().toLatin1());
    emit snapshotReady(m_snapshot);
}

void UsageEngine::saveSnapshot(QJsonObject root) const
{
    root.insert(QStringLiteral("liteDate"), m_snapshot->date.toString(Qt::ISODate));
    root.insert(QStringLiteral("liteUpdatedAt"), m_snapshot->updatedAt.toString(Qt::ISODateWithMs));
    root.insert(QStringLiteral("liteSourceContext"), sourceContext());
    root.insert(QStringLiteral("liteFingerprint"), QString::fromLatin1(m_lastFingerprint.toHex()));
    QSaveFile file(cachePath());
    if (file.open(QIODevice::WriteOnly))
    {
        file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
        file.commit();
    }
}

void UsageEngine::fail(const QString& message)
{
    m_timeout->stop();
    m_busy = false;
    m_stdout.clear();
    m_stderr.clear();
    emit busyChanged(false, QString::fromUtf8(u8"本次统计失败，可点击“立即更新”重试"));
    emit scanFailed(message);
    m_pricing->setScanActive(false);
}

void UsageEngine::savePerformance(qint64 resultMs, qint64 snapshotMs, qint64 outputBytes) const
{
    const QJsonObject timings{
        {QStringLiteral("schemaVersion"), 1},
        {QStringLiteral("applicationVersion"), QCoreApplication::applicationVersion()},
        {QStringLiteral("updatedAt"), m_snapshot->updatedAt.toString(Qt::ISODateWithMs)},
        {QStringLiteral("cachedSnapshotLoadMs"), m_snapshotLoadMs},
        {QStringLiteral("sourceCheckMs"), m_sourceCheckMs},
        {QStringLiteral("scannerMs"), m_scanMs},
        {QStringLiteral("resultProcessingMs"), resultMs},
        {QStringLiteral("snapshotSaveMs"), snapshotMs},
        {QStringLiteral("backendTotalMs"), m_refreshClock.elapsed()},
        {QStringLiteral("reportBytes"), outputBytes},
        {QStringLiteral("windowCount"), m_snapshot->periods.size()}
    };
    // 只覆盖最近一次成功刷新的耗时，不记录会话、项目路径或原始消息。
    QSaveFile file(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + QStringLiteral("/last-refresh-performance.json"));
    if (file.open(QIODevice::WriteOnly))
    {
        file.write(QJsonDocument(timings).toJson(QJsonDocument::Compact));
        file.commit();
    }
}

void UsageEngine::stop()
{
    m_stopping = true;
    if (!m_process)
    {
        return;
    }
    m_refreshTimer->stop();
    m_timeout->stop();
    m_pricing->stop();
    if (m_process->state() != QProcess::NotRunning)
    {
        m_process->kill();
        m_process->waitForFinished(3000);
    }
}
