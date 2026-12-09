#include "ScanControls.h"

QVariantMap scanControlDefaults()
{
    return {
        {"scan_auto", true},
        {"scan_punch", 0.0},
        {"scan_highlights", 0.0},
        {"scan_shadows", 0.0},
        {"scan_fade", 0.0},
        {"scan_fade_color", QStringLiteral("stock")},
        {"scan_color", 0.0},
        {"scan_palette", 0.0},
        {"scan_balance_warmth", 0.0},
        {"scan_balance_tint", 0.0},
        {"scan_black", 0.0},
        {"scan_white", 0.0},
    };
}

const QHash<QString, QPair<double, double>>& scanControlRanges()
{
    static const QHash<QString, QPair<double, double>> ranges = {
        {"scan_punch", {-100.0, 100.0}},
        {"scan_highlights", {-100.0, 100.0}},
        {"scan_shadows", {-100.0, 100.0}},
        {"scan_fade", {0.0, 100.0}},
        {"scan_color", {-100.0, 100.0}},
        {"scan_palette", {-100.0, 100.0}},
        {"scan_balance_warmth", {-100.0, 100.0}},
        {"scan_balance_tint", {-100.0, 100.0}},
        {"scan_black", {-100.0, 100.0}},
        {"scan_white", {-100.0, 100.0}},
    };
    return ranges;
}

const QHash<QString, QString>& scanControlLabels()
{
    static const QHash<QString, QString> labels = {
        {"scan_auto", "Auto scan"},
        {"scan_punch", "Scan contrast"},
        {"scan_highlights", "Scan highlights"},
        {"scan_shadows", "Scan shadows"},
        {"scan_fade", "Fade"},
        {"scan_fade_color", "Fade color"},
        {"scan_color", "Color"},
        {"scan_palette", "Color character"},
        {"scan_balance_warmth", "Scan color warmth"},
        {"scan_balance_tint", "Scan color tint"},
        {"scan_black", "Black point"},
        {"scan_white", "White point"},
    };
    return labels;
}

bool scanKeyAlwaysStored(const QString& key)
{
    return key == QLatin1String("scan_auto");
}

void migrateStoredScan(QVariantMap& merged, const QVariantMap& stored)
{
    if (!stored.contains(QStringLiteral("scan_auto"))) merged.insert(QStringLiteral("scan_auto"), false);
}

bool isScanFadeColor(const QString& value)
{
    return value == QLatin1String("stock") || value == QLatin1String("neutral") ||
           value == QLatin1String("warm") || value == QLatin1String("cool");
}
