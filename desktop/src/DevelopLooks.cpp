#include "DevelopLooks.h"

#include <QtGlobal>

namespace {

QVariantMap neutralLookControls()
{
    return {{"develop_push", 0.0}, {"scan_punch", 0.0}, {"scan_highlights", 0.0}, {"scan_shadows", 0.0},
            {"scan_fade", 0.0}, {"scan_fade_color", QStringLiteral("stock")}, {"scan_color", 0.0},
            {"scan_palette", 0.0}};
}

// Push/Pull steps in thirds of a stop, so its values are compared a little more loosely.
bool sameValue(const QString& key, const QVariant& a, const QVariant& b)
{
    if (a.typeId() == QMetaType::QString || b.typeId() == QMetaType::QString) return a.toString() == b.toString();
    const double tolerance = key == QLatin1String("develop_push") ? 1e-4 : 1e-6;
    return qAbs(a.toDouble() - b.toDouble()) < tolerance;
}

const DevelopLook* findLook(const QString& id)
{
    for (const DevelopLook& look : developLooks())
        if (look.id == id) return &look;
    return nullptr;
}

double exposureFor(const DevelopLook* look, bool reversal)
{
    if (look == nullptr) return 0.0;
    return reversal ? look->filmExposureEvReversal : look->filmExposureEv;
}

}  // namespace

const QList<DevelopLook>& developLooks()
{
    // Starting points for photographic review, not claims about any lab. Each imitates a
    // way film was exposed, developed and scanned; the tone controls carry the film
    // behaviour (Color thins and lightens, opened highlights thin toward white).
    // UI units: Push/Pull in stops (-2..2, thirds); scan sliders -100..100; Fade 0..100.
    static const QList<DevelopLook> looks = {
        {"neutral", "Neutral scan", "Neutral", "A straight scan with Auto scan's levels and balance.",
         {}, 0.0, 0.0},
        {"lab_rich", "Lab rich", "Lab rich", "A careful pro-lab scan: dense color and clean whites.",
         {{"scan_punch", 15.0}, {"scan_highlights", -10.0}, {"scan_shadows", -5.0}, {"scan_color", 20.0},
          {"scan_palette", -10.0}}, 0.0, 0.0},
        {"airy", "Airy", "Airy", "Overexposed and scanned bright: open highlights and soft pastel color.",
         {{"develop_push", -1.0 / 3.0}, {"scan_punch", -20.0}, {"scan_highlights", 35.0}, {"scan_shadows", 15.0},
          {"scan_color", -15.0}, {"scan_palette", -15.0}}, 1.0, 0.4},
        {"pushed", "Pushed", "Pushed", "Pushed one stop: snappy contrast, visible grain and saturated color.",
         {{"develop_push", 1.0}, {"scan_shadows", -10.0}, {"scan_punch", 5.0}}, 0.0, 0.0},
        {"faded", "Faded print", "Faded", "An aging print: lifted blacks, softer contrast and a warm fade.",
         {{"scan_fade", 40.0}, {"scan_fade_color", QStringLiteral("warm")}, {"scan_punch", -15.0},
          {"scan_highlights", 10.0}, {"scan_color", -20.0}, {"scan_palette", -10.0}}, 0.0, 0.0},
        {"moody", "Moody", "Moody", "Underexposed and printed dense: deep shadows, rich cool color.",
         {{"develop_push", 2.0 / 3.0}, {"scan_punch", 10.0}, {"scan_highlights", -15.0}, {"scan_shadows", -30.0},
          {"scan_color", 20.0}, {"scan_palette", 25.0}}, -0.7, -0.5},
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
            if (!sameValue(key, controls.value(key, neutral.value(key)), want)) { same = false; break; }
        }
        if (same) return look.id;
    }
    return QStringLiteral("custom");
}

QVariantMap applyDevelopLook(const QVariantMap& controls, const QString& id, bool reversal)
{
    const DevelopLook* look = findLook(id);
    if (look == nullptr) return controls;
    const DevelopLook* matched = findLook(matchDevelopLook(controls));
    QVariantMap out = controls;
    const QVariantMap neutral = neutralLookControls();
    for (const QString& key : developLookKeys()) out.insert(key, look->controls.value(key, neutral.value(key)));
    const double ev = controls.value(QStringLiteral("film_exposure_ev"), 0.0).toDouble()
        + exposureFor(look, reversal) - exposureFor(matched, reversal);
    out.insert(QStringLiteral("film_exposure_ev"), qBound(-3.0, ev, 3.0));
    return out;
}
