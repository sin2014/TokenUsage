#include "ReferenceUi.h"

#include <QFile>
#include <QLocale>
#include <QPainter>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QtMath>
#include <algorithm>

QString ReferenceUi::modelVendor(const QString& model)
{
    // 顺序与参考项目 vendorPresentation.js 的模型厂商判定保持一致。
    static const QVector<QPair<QString, QString>> rules{
        {QStringLiteral(R"(^(cursor-)?auto$)"), QStringLiteral("cursor")},
        {QStringLiteral(R"((?:^\s*|[/])ernie(?:[-_.:\s][^/]*)?$)"), QStringLiteral("ernie")},
        {QStringLiteral(R"(claude|anthropic|sonnet|opus|haiku)"), QStringLiteral("claude")},
        {QStringLiteral(R"(gpt|openai|codex|^o[134](?:-|$)|o[134]-(mini|pro|preview)|chatgpt)"), QStringLiteral("codex")},
        {QStringLiteral(R"(gemini|gemma|google)"), QStringLiteral("gemini")},
        {QStringLiteral(R"(grok|xai)"), QStringLiteral("xai")},
        {QStringLiteral(R"(deepseek)"), QStringLiteral("deepseek")},
        {QStringLiteral(R"(nemotron|nvidia)"), QStringLiteral("nvidia")},
        {QStringLiteral(R"(llama|meta|(?:^|[^a-z0-9])muse-(?:spark|wonder|glimmer|image|voice)(?:-|$))"), QStringLiteral("meta")},
        {QStringLiteral(R"(mistral|mixtral|codestral)"), QStringLiteral("mistral")},
        {QStringLiteral(R"(qwen|qwq|qvq|qmodel)"), QStringLiteral("qwen")},
        {QStringLiteral(R"(kimi|moonshot|k2d6-agent|k3-agent|(?:^|[^a-z0-9])k[23](?:[^a-z0-9]|$))"), QStringLiteral("kimi")},
        {QStringLiteral(R"(chatglm|\bglm-|\bzai\b|z\.ai|zhipu)"), QStringLiteral("zai")},
        {QStringLiteral(R"(cohere|command-r)"), QStringLiteral("cohere")},
        {QStringLiteral(R"(mimo|xiaomi)"), QStringLiteral("xiaomi")},
        {QStringLiteral(R"(minimax|\babab)"), QStringLiteral("minimax")},
        {QStringLiteral(R"(doubao|\bseed(?:-|$))"), QStringLiteral("doubao")},
        {QStringLiteral(R"(stepfun|step-)"), QStringLiteral("stepfun")},
        {QStringLiteral(R"(hy\d|hunyuan)"), QStringLiteral("hunyuan")},
        {QStringLiteral(R"(^swe[-_]|devin|cognition)"), QStringLiteral("devin")},
        {QStringLiteral(R"(inkling|thinking[ -]?machines)"), QStringLiteral("thinkingmachines")},
        {QStringLiteral(R"(^big-pickle$)"), QStringLiteral("opencode")}
    };
    const QString name = model.toLower();
    for (const auto& rule : rules)
    {
        if (QRegularExpression(rule.first).match(name).hasMatch())
        {
            return rule.second;
        }
    }
    return QString();
}

QColor ReferenceUi::color(const QString& vendor)
{
    static const QMap<QString, QString> colors{
        {QStringLiteral("claude"), QStringLiteral("#cc7c5e")},
        {QStringLiteral("codex"), QStringLiteral("#49a3b0")},
        {QStringLiteral("opencode"), QStringLiteral("#000000")},
        {QStringLiteral("cursor"), QStringLiteral("#000000")},
        {QStringLiteral("ernie"), QStringLiteral("#167ADF")},
        {QStringLiteral("gemini"), QStringLiteral("#4285f4")},
        {QStringLiteral("xai"), QStringLiteral("#000000")},
        {QStringLiteral("deepseek"), QStringLiteral("#4d6bfe")},
        {QStringLiteral("nvidia"), QStringLiteral("#74B71B")},
        {QStringLiteral("meta"), QStringLiteral("#1d65c1")},
        {QStringLiteral("mistral"), QStringLiteral("#fa520f")},
        {QStringLiteral("qwen"), QStringLiteral("#615ced")},
        {QStringLiteral("kimi"), QStringLiteral("#16191e")},
        {QStringLiteral("zai"), QStringLiteral("#000000")},
        {QStringLiteral("cohere"), QStringLiteral("#39594d")},
        {QStringLiteral("xiaomi"), QStringLiteral("#000000")},
        {QStringLiteral("minimax"), QStringLiteral("#f23f5d")},
        {QStringLiteral("doubao"), QStringLiteral("#1E37FC")},
        {QStringLiteral("stepfun"), QStringLiteral("#000000")},
        {QStringLiteral("hunyuan"), QStringLiteral("#0053E0")},
        {QStringLiteral("devin"), QStringLiteral("#000000")},
        {QStringLiteral("thinkingmachines"), QStringLiteral("#000000")}
    };
    return QColor(colors.value(vendor, QStringLiteral("#6ab4f0")));
}

QIcon ReferenceUi::icon(const QString& name)
{
    static QMap<QString, QIcon> cache;
    if (cache.contains(name))
    {
        return cache.value(name);
    }
    const QString file = name == QStringLiteral("xai") ? QStringLiteral("grok") : name;
    QFile source(QStringLiteral(":/icons/") + file + QStringLiteral(".svg"));
    source.open(QIODevice::ReadOnly);
    QByteArray svg = source.readAll();
    svg.replace("currentColor", "#30332f");
    QSvgRenderer renderer(svg);
    QPixmap pixels(48, 48);
    pixels.fill(Qt::transparent);
    QPainter painter(&pixels);
    renderer.render(&painter, QRectF(0, 0, 48, 48));
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(pixels.rect(), QColor(QStringLiteral("#30332f")));
    painter.end();
    const QIcon result(pixels);
    cache.insert(name, result);
    return result;
}

QString ReferenceUi::clientName(const QString& client)
{
    if (client == QStringLiteral("claude"))
    {
        return QStringLiteral("Claude Code");
    }
    if (client == QStringLiteral("codex"))
    {
        return QStringLiteral("Codex");
    }
    return QStringLiteral("OpenCode");
}

QString ReferenceUi::dollars(const UsageTotals& totals)
{
    if (totals.unpriced > 0 && !(totals.costUsd > 0))
    {
        return QString::fromUtf8(u8"—");
    }
    const double amount = qRound64(totals.costUsd * 1000000.0) / 1000000.0;
    const int digits = qAbs(amount) >= 10.0 ? 2 : 4;
    QString label = QLatin1Char('$') + QLocale(QLocale::English).toString(amount, 'f', digits);
    if (totals.unpriced > 0)
    {
        label += QStringLiteral(" + ?");
    }
    return label;
}

QString ReferenceUi::percent(double value, bool smallHint)
{
    if (smallHint && value > 0.0 && value < 1.0)
    {
        return QStringLiteral("<1%");
    }
    return QStringLiteral("%1%").arg(qRound(qMin(100.0, value)));
}

QString ReferenceUi::rate(const UsageTotals& totals, bool burn)
{
    const qint64 tokens = burn ? totals.timedTokens : totals.timedOutput;
    const QString unit = burn ? QStringLiteral(" tok/min") : QStringLiteral(" tok/s");
    if (tokens <= 0 || totals.durationMs <= 0)
    {
        return QString::fromUtf8(u8"—") + unit;
    }
    const double value = qMin(1e12, static_cast<double>(tokens)
        * (burn ? 60000.0 : 1000.0) / static_cast<double>(totals.durationMs));
    const double rounded = qRound64(value);
    if (rounded <= 0.0)
    {
        return QString::fromUtf8(u8"—") + unit;
    }
    const QVector<QPair<double, QString>> units{
        {1e3, QStringLiteral("K")}, {1e6, QStringLiteral("M")}, {1e9, QStringLiteral("B")}
    };
    int index = -1;
    for (int position = units.size() - 1; position >= 0; --position)
    {
        if (rounded >= units[position].first)
        {
            index = position;
            break;
        }
    }
    QString number;
    if (index < 0)
    {
        number = QString::number(qRound64(rounded));
    }
    else
    {
        double scaled = rounded / units[index].first;
        if (qRound64(scaled * 10.0) >= 10000 && index < units.size() - 1)
        {
            ++index;
            scaled = rounded / units[index].first;
        }
        number = QString::number(scaled, 'f', 1);
        if (number.endsWith(QStringLiteral(".0")))
        {
            number.chop(2);
        }
        number += units[index].second;
    }
    return QString::fromUtf8(u8"≈ ") + number + unit;
}

QVariantList ReferenceUi::tokenDetails(const UsageTotals& totals)
{
    const qint64 hit = qMin(totals.total, qMax<qint64>(0, totals.cacheRead));
    const qint64 output = qMin(totals.total - hit, qMax<qint64>(0, totals.output));
    const qint64 miss = qMax<qint64>(0, totals.total - hit - output);
    const qint64 input = hit + miss;
    return {
        QVariantMap{
            {QStringLiteral("label"), QString::fromUtf8(u8"输入（缓存命中）")},
            {QStringLiteral("value"), QLocale(QLocale::English).toString(hit)},
            {QStringLiteral("share"), percent(input > 0 ? static_cast<double>(hit) / input * 100.0 : 0.0)}
        },
        QVariantMap{
            {QStringLiteral("label"), QString::fromUtf8(u8"输入（缓存未命中）")},
            {QStringLiteral("value"), QLocale(QLocale::English).toString(miss)},
            {QStringLiteral("share"), percent(input > 0 ? static_cast<double>(miss) / input * 100.0 : 0.0)}
        },
        QVariantMap{
            {QStringLiteral("label"), QString::fromUtf8(u8"输出")},
            {QStringLiteral("value"), QLocale(QLocale::English).toString(output)}
        }
    };
}

QVariantList ReferenceUi::attributionDetails(const QMap<QString, UsageTotals>& values,
    qint64 total, bool models, bool pricingAvailable)
{
    QStringList keys = values.keys();
    std::sort(keys.begin(), keys.end(), [&values](const QString& left, const QString& right)
    {
        const UsageTotals a = values.value(left);
        const UsageTotals b = values.value(right);
        if (a.total != b.total)
        {
            return a.total > b.total;
        }
        if (a.costUsd != b.costUsd)
        {
            return a.costUsd > b.costUsd;
        }
        return left < right;
    });
    QVariantList result;
    for (const QString& key : keys)
    {
        const UsageTotals usage = values.value(key);
        const QString label = models
            ? (key.isEmpty() ? QString::fromUtf8(u8"未分类") : key) : clientName(key);
        result.append(QVariantMap{
            {QStringLiteral("label"), label},
            {QStringLiteral("value"), usage.total > 0
                ? QLocale(QLocale::English).toString(usage.total)
                : (pricingAvailable ? dollars(usage) : QString::fromUtf8(u8"—"))},
            {QStringLiteral("tokens"), usage.total},
            {QStringLiteral("share"), usage.total > 0
                ? percent(total > 0 ? static_cast<double>(usage.total) / total * 100.0 : 0.0, models)
                : QString()},
            {QStringLiteral("color"), color(models ? modelVendor(key) : key)}
        });
    }
    return result;
}
