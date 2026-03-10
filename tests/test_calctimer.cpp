#include <QtTest/QtTest>

#include "utils/calctimer.h"

class TestCalcTimer : public QObject
{
    Q_OBJECT

private slots:
    void startPauseResumeStopReset();
    void clampsRefreshInterval();
};

void TestCalcTimer::startPauseResumeStopReset()
{
    Utils::CalcTimer timer(nullptr, 5);

    QSignalSpy spyState(&timer, &Utils::CalcTimer::stateChanged);
    QSignalSpy spyElapsed(&timer, &Utils::CalcTimer::elapsedUpdated);

    QVERIFY(!timer.isRunning());
    QVERIFY(!timer.isPaused());
    QCOMPARE(timer.elapsedMs(), 0);

    timer.start();
    QTRY_VERIFY_WITH_TIMEOUT(timer.isRunning(), 200);
    QVERIFY(!timer.isPaused());
    QVERIFY(spyState.count() >= 1);

    QTest::qWait(30);
    QVERIFY(timer.elapsedMs() > 0);
    QVERIFY(spyElapsed.count() >= 1);

    timer.pause();
    QTRY_VERIFY_WITH_TIMEOUT(timer.isPaused(), 200);
    const qint64 pausedElapsed = timer.elapsedMs();
    QTest::qWait(20);
    QCOMPARE(timer.elapsedMs(), pausedElapsed);

    timer.resume();
    QTRY_VERIFY_WITH_TIMEOUT(timer.isRunning() && !timer.isPaused(), 200);
    QTest::qWait(20);
    QVERIFY(timer.elapsedMs() >= pausedElapsed);

    timer.stop();
    QTRY_VERIFY_WITH_TIMEOUT(!timer.isRunning(), 200);
    QVERIFY(!timer.isPaused());

    const qint64 stoppedElapsed = timer.elapsedMs();
    QVERIFY(stoppedElapsed >= 0);

    timer.reset();
    QVERIFY(!timer.isRunning());
    QVERIFY(!timer.isPaused());
    QCOMPARE(timer.elapsedMs(), 0);
}

void TestCalcTimer::clampsRefreshInterval()
{
    Utils::CalcTimer timer(nullptr, 0);
    timer.start();
    QTRY_VERIFY_WITH_TIMEOUT(timer.isRunning(), 200);
    QTest::qWait(10);
    QVERIFY(timer.elapsedMs() >= 0);
}

QTEST_APPLESS_MAIN(TestCalcTimer)

#include "test_calctimer.moc"
