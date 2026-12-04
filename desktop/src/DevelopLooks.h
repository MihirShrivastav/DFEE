#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

// Develop Looks: starting points for the Develop tab (spec 2026-12-04 §3). A Look sets the
// visible Develop sliders only; any later edit shows "Custom". Pure helpers, testable
// without an engine session.

struct DevelopLook {
    QString id;
    QString name;             // menu and history ("Look: Faded print")
    QString shortName;        // under a 52px thumbnail ("Faded")
    QVariantMap controls;     // owned keys the Look moves from neutral
    double filmExposureEv = 0.0;
};

// Neutral scan, Lab rich, Airy, Faded print, Moody (in menu order).
const QList<DevelopLook>& developLooks();
// The keys a Look owns. Film exposure is not one: an exposure nudge never makes "Custom".
const QStringList& developLookKeys();
// The Look whose owned keys all equal controls (a missing key counts as neutral), else "custom".
QString matchDevelopLook(const QVariantMap& controls);
// Sets every owned key to the Look (neutral where it lists none). Film exposure moves by the
// Look's offset relative to the currently matched Look (Custom counts as 0), clamped to -3..3,
// so the user's own exposure trim survives. An unknown id returns controls unchanged.
QVariantMap applyDevelopLook(const QVariantMap& controls, const QString& id);
