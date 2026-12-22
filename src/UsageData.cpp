#include "UsageData.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QSettings>
#include <QSet>
#include <QtMath>

void UsageTotals::add(const UsageTotals& other)
{
    input += other.input;
    output += other.output;
    cacheRead += other.cacheRead;
    cacheWrite += other.cacheWrite;
    reasoning += other.reasoning;
    total += other.total;
    messages += other.messages;
    unpriced += other.unpriced;
    timedOutput += other.timedOutput;
    timedTokens += other.timedTokens;
    durationMs += other.durationMs;
    costUsd += other.costUsd;
}

void UsageTotals::subtract(const UsageTotals& other)
{
    input = qMax<qint64>(0, input - other.input);
    output = qMax<qint64>(0, output - other.output);
    cacheRead = qMax<qint64>(0, cacheRead - other.cacheRead);
    cacheWrite = qMax<qint64>(0, cacheWrite - other.cacheWrite);
    reasoning = qMax<qint64>(0, reasoning - other.reasoning);
    total = qMax<qint64>(0, total - other.total);
    messages = qMax<qint64>(0, messages - other.messages);
    unpriced = qMax<qint64>(0, unpriced - other.unpriced);
    timedOutput = qMax<qint64>(0, timedOutput - other.timedOutput);
    timedTokens = qMax<qint64>(0, timedTokens - other.timedTokens);
    durationMs = qMax<qint64>(0, durationMs - other.durationMs);
    costUsd = qMax(0.0, costUsd - other.costUsd);
}

double UsageTotals::firstNumber(const QJsonObject& object, const QStringList& keys)
{
    for (const QString& key : keys)
    {
        const QJsonValue value = object.value(key);
        double number = 0.0;
        if (value.isDouble())
        {
            number = value.toDouble();
        }
        else if (value.isString())
        {
            QString text = value.toString();
            text.remove(QLatin1Char('$'));
            text.remove(QLatin1Char(','));
            number = text.toDouble();
        }
        if (qIsFinite(number) && number != 0.0)
        {
            return number;
        }
    }
    return 0.0;
}

UsageTotals UsageTotals::fromJson(const QJsonObject& object, const QString& client)
{
    UsageTotals result;
    result.input = qMax<qint64>(0, qRound64(firstNumber(object, {
        QStringLiteral("input"), QStringLiteral("inputTokens"), QStringLiteral("input_tokens")})));
    result.output = qMax<qint64>(0, qRound64(firstNumber(object, {
        QStringLiteral("output"), QStringLiteral("outputTokens"), QStringLiteral("output_tokens")})));
    result.cacheRead = qMax<qint64>(0, qRound64(firstNumber(object, {
        QStringLiteral("cacheRead"), QStringLiteral("cacheReadTokens"), QStringLiteral("cache_read_tokens")})));
    result.cacheWrite = qMax<qint64>(0, qRound64(firstNumber(object, {
        QStringLiteral("cacheWrite"), QStringLiteral("cacheWriteTokens"), QStringLiteral("cache_write_tokens")})));
    result.reasoning = qMax<qint64>(0, qRound64(firstNumber(object, {
        QStringLiteral("reasoning"), QStringLiteral("reasoningTokens"), QStringLiteral("reasoning_tokens")})));

    // 沿用原版口径：Codex 和 OpenCode 的独立推理分项需要并回输出。
    if (client == QStringLiteral("codex") || client == QStringLiteral("opencode"))
    {
        result.output += result.reasoning;
    }
    const qint64 explicitTotal = qRound64(firstNumber(object, {
        QStringLiteral("totalTokens"), QStringLiteral("total_tokens"), QStringLiteral("tokens")}));
    result.total = explicitTotal != 0
        ? qMax<qint64>(0, explicitTotal)
        : result.input + result.output + result.cacheRead + result.cacheWrite;
    result.messages = qMax<qint64>(0, qRound64(firstNumber(object, {
        QStringLiteral("messageCount"), QStringLiteral("messages"), QStringLiteral("message_count")})));
    result.costUsd = firstNumber(object, {
        QStringLiteral("costUsd"), QStringLiteral("cost_usd"), QStringLiteral("cost")});
    result.unpriced = qMin(result.total,
        qMax<qint64>(0, qRound64(object.value(QStringLiteral("unpricedTokens")).toDouble())));

    const QJsonObject performance = object.value(QStringLiteral("performance")).toObject();
    result.timedTokens = qMax<qint64>(0, qRound64(firstNumber(performance, {
        QStringLiteral("timedTokens"), QStringLiteral("timed_tokens")})));
    result.durationMs = qMax<qint64>(0, qRound64(firstNumber(performance, {
        QStringLiteral("totalDurationMs"), QStringLiteral("total_duration_ms"),
        QStringLiteral("timedDurationMs"), QStringLiteral("timed_duration_ms")})));
    if (result.durationMs > 0)
    {
        if (performance.contains(QStringLiteral("timedOutputTokens"))
            || performance.contains(QStringLiteral("timed_output_tokens")))
        {
            const QJsonValue timedOutput = performance.contains(QStringLiteral("timedOutputTokens"))
                ? performance.value(QStringLiteral("timedOutputTokens"))
                : performance.value(QStringLiteral("timed_output_tokens"));
            result.timedOutput = qMax<qint64>(0, qRound64(timedOutput.toDouble()));
            if (client == QStringLiteral("codex") || client == QStringLiteral("opencode"))
            {
                const QJsonValue timedReasoning = performance.contains(QStringLiteral("timedReasoningTokens"))
                    ? performance.value(QStringLiteral("timedReasoningTokens"))
                    : performance.value(QStringLiteral("timed_reasoning_tokens"));
                result.timedOutput += qMax<qint64>(0,
                    qRound64(timedReasoning.toDouble()));
            }
            result.timedOutput = qMin(result.output, result.timedOutput);
        }
        else
        {
            result.timedOutput = result.output;
        }
    }
    return result;
}

QString UsageEntry::key() const
{
    const QChar separator(0x1f);
    return client + separator + session + separator + model + separator + project;
}

UsageEntry UsageEntry::fromJson(const QJsonObject& object)
{
    UsageEntry result;
    result.client = object.value(QStringLiteral("client")).toString().trimmed().toLower();
    if (result.client.contains(QStringLiteral("claude")))
    {
        result.client = QStringLiteral("claude");
    }
    else if (result.client.contains(QStringLiteral("codex")))
    {
        result.client = QStringLiteral("codex");
    }
    else if (result.client.contains(QStringLiteral("opencode")))
    {
        result.client = QStringLiteral("opencode");
    }
    result.model = object.value(QStringLiteral("model")).toString().trimmed();
    result.session = object.value(QStringLiteral("sessionId")).toString();
    result.title = object.value(QStringLiteral("sessionTitle")).toString();
    result.project = object.value(QStringLiteral("projectId")).toString();
    result.projectLabel = object.value(QStringLiteral("projectLabel")).toString();
    result.startedAt = QDateTime::fromString(object.value(QStringLiteral("startedAt")).toString(), Qt::ISODateWithMs);
    result.lastUsedAt = QDateTime::fromString(object.value(QStringLiteral("lastUsedAt")).toString(), Qt::ISODateWithMs);
    result.usage = UsageTotals::fromJson(object, result.client);
    return result;
}

UsageTotals UsageReport::totals(const QString& client) const
{
    UsageTotals result;
    for (const UsageEntry& entry : entries)
    {
        if (client.isEmpty() || entry.client == client)
        {
            result.add(entry.usage);
        }
    }
    return result;
}

int UsageReport::sessionCount(const QString& client) const
{
    QSet<QString> sessions;
    for (const UsageEntry& entry : entries)
    {
        if ((client.isEmpty() || entry.client == client) && !entry.session.isEmpty())
        {
            sessions.insert(entry.client + QChar(0x1f) + entry.session);
        }
    }
    return sessions.size();
}

void UsageReport::add(const UsageReport& other)
{
    for (auto iterator = other.entries.cbegin(); iterator != other.entries.cend(); ++iterator)
    {
        if (entries.contains(iterator.key()))
        {
            UsageEntry& target = entries[iterator.key()];
            target.usage.add(iterator.value().usage);
            if (iterator.value().lastUsedAt > target.lastUsedAt)
            {
                target.lastUsedAt = iterator.value().lastUsedAt;
                target.title = iterator.value().title;
            }
        }
        else
        {
            entries.insert(iterator.key(), iterator.value());
        }
    }
}

void UsageReport::replaceToday(const UsageReport& previous, const UsageReport& current)
{
    // 用今日的精确分项替换锚点中的今日贡献，不按增长率估算历史用量。
    for (auto iterator = previous.entries.cbegin(); iterator != previous.entries.cend(); ++iterator)
    {
        auto target = entries.find(iterator.key());
        if (target != entries.end())
        {
            target.value().usage.subtract(iterator.value().usage);
            if (target.value().usage.total == 0 && target.value().usage.costUsd == 0.0)
            {
                entries.erase(target);
            }
        }
    }
    add(current);
}

UsageReport UsageReport::fromJson(const QJsonObject& object)
{
    UsageProjectResolver projects;
    return fromJson(object, projects);
}

UsageReport UsageReport::fromJson(const QJsonObject& object, UsageProjectResolver& projects)
{
    UsageReport report;
    QMap<QString, QJsonObject> workspaces;
    for (const QJsonValue& value : object.value(QStringLiteral("workspaces")).toArray())
    {
        const QJsonObject workspace = value.toObject();
        workspaces.insert(workspace.value(QStringLiteral("workspaceKey")).toString(), workspace);
    }
    const QJsonArray rows = object.value(QStringLiteral("entries")).toArray();
    for (const QJsonValue& value : rows)
    {
        const QJsonObject row = value.toObject();
        UsageEntry entry = UsageEntry::fromJson(row);
        if (entry.client != QStringLiteral("claude") && entry.client != QStringLiteral("codex")
            && entry.client != QStringLiteral("opencode"))
        {
            continue;
        }
        if (entry.usage.total == 0 && entry.usage.costUsd == 0.0)
        {
            continue;
        }
        const QString workspaceKey = row.value(QStringLiteral("workspaceKey")).toString();
        const QJsonObject workspace = workspaces.value(workspaceKey);
        const QString path = workspace.value(QStringLiteral("path")).toString().trimmed();
        if (!path.isEmpty())
        {
            entry.projectPath = projects.resolve(path);
            entry.project = entry.projectPath.toLower().normalized(QString::NormalizationForm_C);
            entry.projectLabel = QFileInfo(entry.projectPath).fileName();
            if (entry.projectLabel.isEmpty())
            {
                entry.projectLabel = QDir::toNativeSeparators(entry.projectPath);
            }
        }
        else if (!workspaceKey.isEmpty())
        {
            // 无法解码的目录不冒充已识别项目，也不丢弃其 Token。
            entry.project = workspaceKey;
            entry.projectLabel = row.value(QStringLiteral("workspaceLabel")).toString();
        }
        const QString key = entry.key();
        if (report.entries.contains(key))
        {
            report.entries[key].usage.add(entry.usage);
        }
        else
        {
            report.entries.insert(key, entry);
        }
    }
    return report;
}

QString UsageReport::resolveProjectRoot(const QString& path)
{
    UsageProjectResolver projects;
    return projects.resolve(path);
}

UsageProjectResolver::UsageProjectResolver()
    : m_remembered(QSettings::IniFormat, QSettings::UserScope,
        QStringLiteral("TokenUsageLite"), QStringLiteral("ProjectRoots"))
{
}

QString UsageProjectResolver::resolve(const QString& path)
{
    const QString normalized = QDir::fromNativeSeparators(path.trimmed());
    const auto cached = m_roots.constFind(normalized);
    if (cached != m_roots.cend())
    {
        return cached.value();
    }
    // 同一份快照的多个时间范围共用结果，下一轮刷新仍重新读取项目元数据。
    const QString root = resolveUncached(normalized);
    m_roots.insert(normalized, root);
    return root;
}

QString UsageProjectResolver::resolveUncached(const QString& normalized)
{
    const QString key = QString::fromLatin1(normalized.toLower().toUtf8().toHex());
    const QFileInfo gitInfo(QDir(normalized).filePath(QStringLiteral(".git")));
    if (gitInfo.isDir())
    {
        return normalized;
    }
    QFile gitFile(gitInfo.filePath());
    if (gitInfo.isFile() && gitFile.open(QIODevice::ReadOnly))
    {
        const QString pointer = QString::fromUtf8(gitFile.readAll()).trimmed();
        if (pointer.startsWith(QStringLiteral("gitdir:")))
        {
            const QString gitDir = QDir(normalized).absoluteFilePath(pointer.mid(7).trimmed());
            QFile commonFile(QDir(gitDir).filePath(QStringLiteral("commondir")));
            if (commonFile.open(QIODevice::ReadOnly))
            {
                const QString common = QDir::cleanPath(QDir(gitDir).absoluteFilePath(
                    QString::fromUtf8(commonFile.readAll()).trimmed()));
                const QString root = QFileInfo(common).fileName() == QStringLiteral(".git")
                    ? QFileInfo(common).absolutePath() : common;
                m_remembered.setValue(key, root);
                return root;
            }
        }
    }
    return m_remembered.value(key, normalized).toString();
}
