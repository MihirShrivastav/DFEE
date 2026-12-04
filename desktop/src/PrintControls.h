#pragma once

#include <QHash>
#include <QPair>
#include <QString>
#include <QVariantMap>

// Print tab rules for the density print model (print_pipeline: print_density_v1), kept
// as pure helpers so they are testable without an engine session.

struct PrintStockInfo {
    QString pipeline;        // "print_density_v1", "print_v2" or ""
    double density = 0.0;    // default timing, printer points
    double c = 0.0;
    double m = 0.0;
    double y = 0.0;
};

// Defaults for a new edit: Auto timing off, timing at zero (a print stock then sets its own).
QVariantMap printTimingDefaults();
// Slider ranges in printer points: Density +/-24, each light +/-12.
const QHash<QString, QPair<double, double>>& printTimingRanges();
// History labels for the timing keys.
const QHash<QString, QString>& printTimingLabels();
// Chooses a print stock. A density-model stock writes its default timing into the
// timing keys; other stocks leave every other key as it is.
void applyPrintStock(QVariantMap& controls, const QString& id, const QHash<QString, PrintStockInfo>& stocks);
// The timing a slider resets to for this print stock (its default timing, or zero).
QVariantMap printTimingNeutral(const QString& id, const QHash<QString, PrintStockInfo>& stocks);
// Print films print from colour negatives only. "none" is not a negative.
bool printAllowedFor(const QString& stockId, const QString& catalogGroup);
// Editorial Matte moved from the print list to the Texture tab's Paper finish. An edit
// saved with it reopens as no print stock plus the Matte paper finish.
void migrateStoredPrint(QVariantMap& merged);
