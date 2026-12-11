#include "PreviewScheduling.h"

#include <QtTest>

class PreviewSchedulingTest : public QObject {
    Q_OBJECT
private slots:
    // During a drag every finished frame is older than the newest input. It must still
    // replace an older frame, or the image freezes until the drag ends.
    void publishesNewerFrameOfSamePhotoDuringDrag()
    {
        QVERIFY(preview_scheduling::shouldPublish(/*revision*/ 7, /*photoFirst*/ 3, /*shown*/ 5));
    }

    void neverReplacesANewerFrameWithAnOlderOne()
    {
        QVERIFY(!preview_scheduling::shouldPublish(5, 3, 7));
        QVERIFY(!preview_scheduling::shouldPublish(7, 3, 7));
    }

    // A render of the photo the user left must not appear over the new photo.
    void rejectsFramesOfThePreviousPhoto()
    {
        QVERIFY(!preview_scheduling::shouldPublish(2, 3, 0));
        QVERIFY(!preview_scheduling::shouldPublish(2, 3, 1));
    }

    void publishesTheFirstFrameOfANewPhoto()
    {
        QVERIFY(preview_scheduling::shouldPublish(3, 3, 2));
        QVERIFY(preview_scheduling::shouldPublish(1, 1, 0));
    }

    // Film tiles wait until the user has paused editing, so drag renders never queue
    // behind them.
    void holdsFilmTilesWhileEditing()
    {
        using preview_scheduling::kTileHoldMs;
        QCOMPARE(preview_scheduling::tileHoldRemainingMs(0), kTileHoldMs);
        QCOMPARE(preview_scheduling::tileHoldRemainingMs(kTileHoldMs - 1), 1);
        QCOMPARE(preview_scheduling::tileHoldRemainingMs(kTileHoldMs), 0);
        QCOMPARE(preview_scheduling::tileHoldRemainingMs(10 * kTileHoldMs), 0);
    }

    void tilesRunWhenNothingWasEdited()
    {
        QCOMPARE(preview_scheduling::tileHoldRemainingMs(-1), 0);
    }
};

QTEST_GUILESS_MAIN(PreviewSchedulingTest)
#include "preview_scheduling_test.moc"
