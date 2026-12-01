#pragma once

#include <QJsonObject>
#include <QString>

// Storage contract only. The renderer does not consume these offsets yet.
namespace FilmCharacterEdit {

inline constexpr int kVersion = 1;

// Missing fields are neutral. Unknown fields are retained for round trips.
// Returns false for unsupported versions, malformed values, or non-finite data.
bool validate(const QJsonObject& edit, QString* error = nullptr);

} // namespace FilmCharacterEdit
