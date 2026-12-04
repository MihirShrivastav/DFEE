#include "DevelopLooks.h"

#include <QtGlobal>

namespace {

QVariantMap neutralLookControls()
{
    return {{"scan_punch", 0.0}, {"scan_highlights", 0.0}, {"scan_shadows", 0.0}, {"scan_fade", 0.0},
            {"scan_fade_color", QStringLiteral("stock")}, {"scan_color", 0.0}, {"scan_palette", 0.0},
            {"crossover", 100.0}};
}

bool sameValue(const QVariant& a, const QVariant& b)
{
    if (a.typeId() == QMetaType::QString || b.typeId() == QMetaType::QString) return a.toString() == b.toString();
    return qAbs(a.toDouble() - b.toDouble()) < 1e-6;
}

const DevelopLook* findLook(const QString& id)
{
    for (const DevelopLook& look : developLooks())
        if (look.id == id) return &look;
    return nullptr;
}

}  // namespace

const QList<DevelopLook>& developLooks()
{
    // Starting points for photographic review (spec §3), not claims about any lab.
    // UI units: scan sliders -100..100, Fade 0..100, Crossover 0..200 (neutral 100).
    static const QList<DevelopLook> looks = {
        {"neutral", "Neutral scan", "Neutral", {}, 0.0},
        {"lab_rich", "Lab rich", "Lab rich", {{"scan_punch", 25.0}, {"scan_color", 20.0}, {"scan_palette", -15.0}}, 0.0},
        {"airy", "Airy", "Airy", {{"scan_highlights", 40.0}, {"scan_punch", -20.0}, {"scan_color", -10.0},
                          {"scan_palette", -15.0}}, 1.3},
        {"faded", "Faded print", "Faded", {{"scan_fade", 45.0}, {"scan_fade_color", QStringLiteral("stock")},
                                  {"scan_punch", -15.0}, {"scan_color", -20.0}}, 0.0},
        {"moody", "Moody", "Moody", {{"scan_shadows", -40.0}, {"scan_punch", 15.0}, {"scan_color", 30.0},
                            {"scan_palette", 30.0}, {"crossover", 130.0}}, -0.7},
    };
    return looks;
}

const QStringList& developLookKeys()
{
    static const QStringList keys = neutralLookControls().keys();
    return keys;
}

QString matchDevelopLook(const QVariantMap& controls)
{
    const QVariantMap neutral = neutralLookControls();
    for (const DevelopLook& look : developLooks()) {
        bool same = true;
        for (const QString& key : developLookKeys()) {
            const QVariant want = look.controls.value(key, neutral.value(key));
            if (!sameValue(controls.value(key, neutral.value(key)), want)) { same = false; break; }
        }
        if (same) return look.id;
    }
    return QStringLiteral("custom");
}

QVariantMap applyDevelopLook(const QVariantMap& controls, const QString& id)
{
    const DevelopLook* look = findLook(id);
    if (look == nullptr) return controls;
    const DevelopLook* matched = findLook(matchDevelopLook(controls));
    const double fromEv = matched != nullptr ? matched->filmExposureEv : 0.0;
    QVariantMap out = controls;
    const QVariantMap neutral = neutralLookControls();
    for (const QString& key : developLookKeys()) out.insert(key, look->controls.value(key, neutral.value(key)));
    const double ev = controls.value(QStringLiteral("film_exposure_ev"), 0.0).toDouble() + look->filmExposureEv - fromEv;
    out.insert(QStringLiteral("film_exposure_ev"), qBound(-3.0, ev, 3.0));
    return out;
}
