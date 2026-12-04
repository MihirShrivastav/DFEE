#include "PrintControls.h"

QVariantMap printTimingDefaults()
{
    return {{"print_auto_timing", false},
            {"print_density", 0.0},
            {"print_light_c", 0.0},
            {"print_light_m", 0.0},
            {"print_light_y", 0.0}};
}

const QHash<QString, QPair<double, double>>& printTimingRanges()
{
    static const QHash<QString, QPair<double, double>> ranges = {
        {"print_density", {-24.0, 24.0}},
        {"print_light_c", {-12.0, 12.0}},
        {"print_light_m", {-12.0, 12.0}},
        {"print_light_y", {-12.0, 12.0}},
    };
    return ranges;
}

const QHash<QString, QString>& printTimingLabels()
{
    static const QHash<QString, QString> labels = {
        {"print_auto_timing", "Auto timing"},
        {"print_density", "Print density"},
        {"print_light_c", "Printer light: cyan"},
        {"print_light_m", "Printer light: magenta"},
        {"print_light_y", "Printer light: yellow"},
    };
    return labels;
}

QVariantMap printTimingNeutral(const QString& id, const QHash<QString, PrintStockInfo>& stocks)
{
    const PrintStockInfo info = stocks.value(id);
    if (info.pipeline != QLatin1String("print_density_v1"))
        return {{"print_density", 0.0}, {"print_light_c", 0.0}, {"print_light_m", 0.0}, {"print_light_y", 0.0}};
    return {{"print_density", info.density}, {"print_light_c", info.c}, {"print_light_m", info.m}, {"print_light_y", info.y}};
}

void applyPrintStock(QVariantMap& controls, const QString& id, const QHash<QString, PrintStockInfo>& stocks)
{
    controls.insert("print_stock", id);
    if (stocks.value(id).pipeline != QLatin1String("print_density_v1")) return;
    const QVariantMap timing = printTimingNeutral(id, stocks);
    for (auto it = timing.cbegin(); it != timing.cend(); ++it) controls.insert(it.key(), it.value());
}

bool printAllowedFor(const QString& stockId, const QString& catalogGroup)
{
    return stockId != QLatin1String("none") && catalogGroup == QLatin1String("negative");
}

void migrateStoredPrint(QVariantMap& merged)
{
    if (merged.value(QStringLiteral("print_stock")).toString() != QLatin1String("editorial_matte")) return;
    merged.insert(QStringLiteral("print_stock"), QStringLiteral("none"));
    merged.insert(QStringLiteral("paper_finish"), QStringLiteral("matte"));
}
