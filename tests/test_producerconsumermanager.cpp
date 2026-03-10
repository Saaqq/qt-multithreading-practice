#include <QtTest/QtTest>

#include <QCoreApplication>
#include <QSignalSpy>

#include "scenes/producerconsumer/producerconsumermanager.h"

class TestProducerConsumerManager : public QObject
{
    Q_OBJECT

private slots:
    void completesFiniteWorkload();
    void pauseResumeFreezesProgress();
    void recordsTaskLifecycleTrace();
};

void TestProducerConsumerManager::completesFiniteWorkload()
{
    ProducerConsumerManager manager;
    ProducerConsumerConfig config;
    config.producerCount = 2;
    config.consumerCount = 2;
    config.queueCapacity = 4;
    config.totalTasks = 40;
    config.produceDelayMs = 1;
    config.consumeDelayMs = 1;

    QVERIFY(manager.initialize(config));

    QSignalSpy completedSpy(&manager, &ProducerConsumerManager::taskCompleted);
    QVERIFY(manager.start());
    QTRY_COMPARE_WITH_TIMEOUT(completedSpy.count(), 1, 10000);

    const auto snap = manager.snapshot();
    QCOMPARE(snap.producedCount, config.totalTasks);
    QCOMPARE(snap.consumedCount, config.totalTasks);
}

void TestProducerConsumerManager::pauseResumeFreezesProgress()
{
    ProducerConsumerManager manager;
    ProducerConsumerConfig config;
    config.producerCount = 1;
    config.consumerCount = 1;
    config.queueCapacity = 2;
    config.totalTasks = 50;
    config.produceDelayMs = 3;
    config.consumeDelayMs = 3;

    QVERIFY(manager.initialize(config));
    QVERIFY(manager.start());

    QTest::qWait(80);
    manager.pause();
    QTRY_VERIFY_WITH_TIMEOUT(manager.isPaused(), 1000);

    // Allow in-flight producer/consumer iterations to observe paused state.
    QTest::qWait(100);
    const auto paused = manager.snapshot();
    QTest::qWait(120);
    const auto stillPaused = manager.snapshot();
    QCOMPARE(paused.producedCount, stillPaused.producedCount);
    QCOMPARE(paused.consumedCount, stillPaused.consumedCount);

    manager.resume();
    QTRY_VERIFY_WITH_TIMEOUT(!manager.isPaused(), 1000);
    QVERIFY(manager.waitForCompletion(10000));
    const auto finalSnap = manager.snapshot();
    QCOMPARE(finalSnap.consumedCount, config.totalTasks);
}

void TestProducerConsumerManager::recordsTaskLifecycleTrace()
{
    ProducerConsumerManager manager;
    ProducerConsumerConfig config;
    config.producerCount = 2;
    config.consumerCount = 2;
    config.queueCapacity = 3;
    config.totalTasks = 30;
    config.produceDelayMs = 1;
    config.consumeDelayMs = 1;

    QVERIFY(manager.initialize(config));
    QVERIFY(manager.start());
    QVERIFY(manager.waitForCompletion(10000));

    const auto snap = manager.snapshot();
    QCOMPARE(snap.taskTimeline.size(), config.totalTasks);

    for (int i = 0; i < snap.taskTimeline.size(); ++i) {
        const auto &trace = snap.taskTimeline[i];
        QCOMPARE(trace.taskId, i);
        QVERIFY(trace.producerId >= 0);
        QVERIFY(trace.consumerId >= 0);
        QCOMPARE(trace.status, TaskStatus::Done);
        QVERIFY(trace.createdAtMs >= 0);
        QVERIFY(trace.queuedAtMs >= 0);
        QVERIFY(trace.processingAtMs >= 0);
        QVERIFY(trace.doneAtMs >= 0);
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestProducerConsumerManager tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_producerconsumermanager.moc"
