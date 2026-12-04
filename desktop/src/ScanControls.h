#pragma once

#include <QHash>
#include <QPair>
#include <QString>
#include <QVariantMap>

// Develop & Scan edit keys (engine stage after grain). Pure helpers so the stored-edit rule
// is testable without an engine session.

// Neutral defaults. scan_auto stays off until the inspector shows its switch (Phase 3).
QVariantMap scanControlDefaults();
// Slider ranges: -100..100, Fade 0..100. One shared table, so iterators from separate calls
// compare safely.
const QHash<QString, QPair<double, double>>& scanControlRanges();
// History labels. Highlights and Shadows say "Scan" to stay apart from Fine-tune's.
const QHash<QString, QString>& scanControlLabels();
// Keys written to stored edits even at their default, so a later default change cannot
// alter an edit made before it.
bool scanKeyAlwaysStored(const QString& key);
// An edit stored before Develop & Scan has no scan_auto: it renders as before (Auto scan off).
void migrateStoredScan(QVariantMap& merged, const QVariantMap& stored);
bool isScanFadeColor(const QString& value);
