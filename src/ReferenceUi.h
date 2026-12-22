#pragma once

#include "UsageData.h"

#include <QIcon>
#include <QVariantList>

class ReferenceUi
{
public:
    static QString modelVendor(const QString& model);
    static QColor color(const QString& vendor);
    static QIcon icon(const QString& name);
    static QString clientName(const QString& client);
    static QString dollars(const UsageTotals& totals);
    static QString percent(double value, bool smallHint = true);
    static QString rate(const UsageTotals& totals, bool burn);
    static QVariantList tokenDetails(const UsageTotals& totals);
    static QVariantList attributionDetails(const QMap<QString, UsageTotals>& values,
        qint64 total, bool models, bool pricingAvailable = true);
};
