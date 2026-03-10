#include <QtTest/QtTest>

#include <future>

#include "scenes/producerconsumer/boundedqueue.h"
#include "scenes/producerconsumer/taskitem.h"

class TestBoundedQueue : public QObject
{
    Q_OBJECT

private slots:
    void pushPopBasic();
    void closeUnblocksWaiter();
};

void TestBoundedQueue::pushPopBasic()
{
    BoundedQueue<TaskItem> queue(2);
    QVERIFY(queue.push(TaskItem{1}));
    QVERIFY(queue.push(TaskItem{2}));
    QCOMPARE(static_cast<int>(queue.size()), 2);

    TaskItem item;
    QVERIFY(queue.pop(item));
    QCOMPARE(item.taskId, 1);
    QVERIFY(queue.pop(item));
    QCOMPARE(item.taskId, 2);
}

void TestBoundedQueue::closeUnblocksWaiter()
{
    BoundedQueue<TaskItem> queue(1);
    auto future = std::async(std::launch::async, [&queue]() {
        TaskItem item;
        return queue.pop(item);
    });

    QTest::qWait(50);
    queue.close();
    QVERIFY(!future.get());
}

QTEST_APPLESS_MAIN(TestBoundedQueue)

#include "test_boundedqueue.moc"
