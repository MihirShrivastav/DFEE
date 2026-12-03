#include "FilmCharacterEdit.h"

#include <QJsonValue>
#include <QJsonDocument>
#include <QStringList>

#include <cmath>

#if DFEE_HAS_OPENCV
#include "dfee/film_character.hpp"
#endif

namespace FilmCharacterEdit {
namespace {
bool fail(QString* error, const QString& message)
{
    if (error) *error = message;
    return false;
}

bool offsets(const QJsonObject& object, const QStringList& keys, QString* error)
{
    for (const QString& key : keys) {
        if (!object.contains(key)) continue;
        const QJsonValue value = object.value(key);
        if (!value.isDouble() || !std::isfinite(value.toDouble()))
            return fail(error, QStringLiteral("Invalid offset: %1").arg(key));
    }
    return true;
}

bool objectField(const QJsonObject& parent, const QString& name, QJsonObject& out, QString* error)
{
    if (!parent.contains(name)) { out = {}; return true; }
    if (!parent.value(name).isObject()) return fail(error, QStringLiteral("Expected object: %1").arg(name));
    out = parent.value(name).toObject();
    return true;
}
}

bool validate(const QJsonObject& edit, QString* error)
{
    if (error) error->clear();
    const QJsonValue version = edit.value(QStringLiteral("version"));
    if (version.isDouble() && version.toDouble() == 2.0) {
#if DFEE_HAS_OPENCV
        try {
            (void)dfee::character_profile_from_edit_json(QJsonDocument(edit).toJson(QJsonDocument::Compact).toStdString());
            return true;
        } catch (const std::exception& e) {
            return fail(error, QString::fromUtf8(e.what()));
        }
#else
        return fail(error, QStringLiteral("Film character version 2 is not supported in this build"));
#endif
    }
    if (!version.isDouble() || version.toDouble() != kVersion)
        return fail(error, QStringLiteral("Unsupported film character edit version"));
    QJsonObject palette, crossover, neutral, families;
    if (!objectField(edit, QStringLiteral("palette"), palette, error) ||
        !objectField(edit, QStringLiteral("crossover"), crossover, error) ||
        !objectField(crossover, QStringLiteral("neutral"), neutral, error) ||
        !objectField(crossover, QStringLiteral("families"), families, error)) return false;
    const QStringList names = {"red", "orange", "yellow", "green", "cyan", "blue", "magenta"};
    const QStringList zones = {"shadow", "midtone", "highlight"};
    const QStringList colorKeys = {"hue", "chroma", "depth"};
    for (const QString& name : names) {
        QJsonObject item, family;
        if (!objectField(palette, name, item, error) || !offsets(item, colorKeys, error) ||
            !objectField(families, name, family, error)) return false;
        for (const QString& zone : zones) {
            QJsonObject anchor;
            if (!objectField(family, zone, anchor, error) || !offsets(anchor, colorKeys, error)) return false;
        }
    }
    for (const QString& zone : zones) {
        QJsonObject anchor;
        if (!objectField(neutral, zone, anchor, error) ||
            !offsets(anchor, {"a", "b"}, error)) return false;
    }
    return true;
}
} // namespace FilmCharacterEdit
