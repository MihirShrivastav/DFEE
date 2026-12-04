#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

// Develop Looks: starting points for the Develop tab (spec 2026-12-04 develop controls
// redesign). A Look sets the Develop sliders it owns (Push/Pull, tone, Color, Color
// character); any later edit shows "Custom". It never sets Tonal cast, which belongs to
// the film. Pure helpers, testable without an engine session.

struct DevelopLook {
    QString id;
    QString name;             // menu and history ("Look: Faded print")
    QString shortName;        // under a 52px thumbnail ("Faded")
    QString intent;           // the tile's tooltip: what the Look imitates
    QVariantMap controls;     // owned keys the Look moves from neutral
    double filmExposureEv = 0.0;          // film exposure offset on negative and B&W film
    double filmExposureEvReversal = 0.0;  // on slide film, which clips sooner
};

// Neutral scan, Lab rich, Airy, Pushed, Faded print, Moody (in menu order).
const QList<DevelopLook>& developLooks();
// The keys a Look owns. Film exposure is not one: an exposure nudge never makes "Custom".
const QStringList& developLookKeys();
// The Look whose owned keys all equal controls (a missing key counts as neutral), else "custom".
QString matchDevelopLook(const QVariantMap& controls);
// Sets every owned key to the Look (neutral where it lists none). Film exposure moves by the
// Look's offset for the stock type relative to the currently matched Look (Custom counts as
// 0), clamped to -3..3, so the user's own exposure trim survives. An unknown id returns
// controls unchanged.
QVariantMap applyDevelopLook(const QVariantMap& controls, const QString& id, bool reversal = false);
