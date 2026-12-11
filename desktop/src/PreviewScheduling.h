#pragma once

#include <QtGlobal>

// Pure scheduling rules for the canvas preview, kept apart from EngineController so
// they can be unit-tested. See docs/performance-optimization/interactive-benchmark-20261211.md.
namespace preview_scheduling {

// A finished preview replaces the one on screen when it belongs to the current photo
// (its revision is at or after that photo's first revision) and is newer than the frame
// shown. During a drag, every finished frame is older than the newest input; publishing
// it anyway gives continuous feedback, and the newest request still renders last.
constexpr bool shouldPublish(quint64 revision, quint64 photoFirstRevision, quint64 shownRevision)
{
    return revision >= photoFirstRevision && revision > shownRevision;
}

// Film tiles start only after the user has paused editing this long, so the renders
// for a drag never queue behind a tile.
constexpr int kTileHoldMs = 800;

// Milliseconds the film tiles must still wait; 0 when they may start. A negative
// value means nothing has been edited.
constexpr int tileHoldRemainingMs(qint64 sinceLastEditMs)
{
    if (sinceLastEditMs < 0 || sinceLastEditMs >= kTileHoldMs) return 0;
    return kTileHoldMs - static_cast<int>(sinceLastEditMs);
}

}  // namespace preview_scheduling
