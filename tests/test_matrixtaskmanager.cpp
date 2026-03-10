#include <QtTest/QtTest>

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include <QCoreApplication>

#include "scenes/matrix/matrixtaskmanager.h"
#include "scenes/matrix/matrixmultiply.h"

static MatrixPtr makeMatrix(int n, double fill = 0.0)
{
    return std::make_shared<Matrix>(static_cast<size_t>(n), std::vector<double>(static_cast<size_t>(n), fill));
}

static void fillPattern(Matrix &m)
{
    for (size_t i = 0; i < m.size(); ++i) {
        for (size_t j = 0; j < m[i].size(); ++j) {
            m[i][j] = static_cast<double>((i + 1) * 10 + (j + 1));
        }
    }
}

static bool matricesAlmostEqual(const Matrix &a, const Matrix &b, double eps = 1e-12)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].size() != b[i].size()) {
            return false;
        }
        for (size_t j = 0; j < a[i].size(); ++j) {
            if (std::fabs(a[i][j] - b[i][j]) > eps) {
                return false;
            }
        }
    }
    return true;
}

class TestMatrixTaskManager : public QObject
{
    Q_OBJECT

private slots:
    void completesAndMatchesBaseline();
    void threadCountGreaterThanRowsStillCompletes();
    void stopCancelsAndEmitsTaskStopped();
    void pauseResumeWorks();
    void perWorkerPauseResumeWorks();
};

void TestMatrixTaskManager::completesAndMatchesBaseline()
{
    MatrixTaskManager mgr;
    QVERIFY(mgr.initialize(2));

    const int n = 20;
    MatrixPtr A = makeMatrix(n);
    MatrixPtr B = makeMatrix(n);
    MatrixPtr C = makeMatrix(n, 0.0);
    Matrix baseline = *makeMatrix(n, 0.0);
    fillPattern(*A);
    fillPattern(*B);

    std::string err;
    QVERIFY(MatrixOps::multiplyBaselineSafe(*A, *B, baseline, n, n, &err));
    QVERIFY2(err.empty(), err.c_str());

    QSignalSpy spyCompleted(&mgr, &MatrixTaskManager::taskCompleted);
    QSignalSpy spyError(&mgr, &MatrixTaskManager::errorOccurred);

    QVERIFY(mgr.startTask(A, B, C, 0));
    QTRY_COMPARE_WITH_TIMEOUT(spyError.count(), 0, 2000);
    QTRY_COMPARE_WITH_TIMEOUT(spyCompleted.count(), 1, 10000);

    QVERIFY(matricesAlmostEqual(*C, baseline));
}

void TestMatrixTaskManager::threadCountGreaterThanRowsStillCompletes()
{
    MatrixTaskManager mgr;
    QVERIFY(mgr.initialize(8));

    const int n = 2;
    MatrixPtr A = makeMatrix(n);
    MatrixPtr B = makeMatrix(n);
    MatrixPtr C = makeMatrix(n, 0.0);
    fillPattern(*A);
    fillPattern(*B);

    QSignalSpy spyCompleted(&mgr, &MatrixTaskManager::taskCompleted);
    QVERIFY(mgr.startTask(A, B, C, 0));
    QTRY_COMPARE_WITH_TIMEOUT(spyCompleted.count(), 1, 5000);
}

void TestMatrixTaskManager::stopCancelsAndEmitsTaskStopped()
{
    MatrixTaskManager mgr;
    QVERIFY(mgr.initialize(4));

    const int n = 80;
    MatrixPtr A = makeMatrix(n);
    MatrixPtr B = makeMatrix(n);
    MatrixPtr C = makeMatrix(n, 0.0);
    fillPattern(*A);
    fillPattern(*B);

    QSignalSpy spyStopped(&mgr, &MatrixTaskManager::taskStopped);
    QSignalSpy spyCompleted(&mgr, &MatrixTaskManager::taskCompleted);

    QVERIFY(mgr.startTask(A, B, C, 1));
    QTest::qWait(20);
    mgr.stopTask();

    QTRY_COMPARE_WITH_TIMEOUT(spyStopped.count(), 1, 10000);
    QCOMPARE(spyCompleted.count(), 0);
    QVERIFY(!mgr.isRunning());
    QVERIFY(!mgr.isPaused());
}

void TestMatrixTaskManager::pauseResumeWorks()
{
    MatrixTaskManager mgr;
    QVERIFY(mgr.initialize(2));

    const int n = 60;
    MatrixPtr A = makeMatrix(n);
    MatrixPtr B = makeMatrix(n);
    MatrixPtr C = makeMatrix(n, 0.0);
    fillPattern(*A);
    fillPattern(*B);

    QSignalSpy spyCompleted(&mgr, &MatrixTaskManager::taskCompleted);
    QVERIFY(mgr.startTask(A, B, C, 1));
    QTRY_VERIFY_WITH_TIMEOUT(mgr.isRunning(), 1000);

    mgr.pauseTask();
    QTRY_VERIFY_WITH_TIMEOUT(mgr.isPaused(), 1000);
    QVERIFY(mgr.isRunning());

    QTest::qWait(50);

    mgr.resumeTask();
    QTRY_VERIFY_WITH_TIMEOUT(!mgr.isPaused(), 1000);

    QTRY_COMPARE_WITH_TIMEOUT(spyCompleted.count(), 1, 15000);
}

void TestMatrixTaskManager::perWorkerPauseResumeWorks()
{
    MatrixTaskManager mgr;
    QVERIFY(mgr.initialize(2));

    const int n = 80;
    MatrixPtr A = makeMatrix(n);
    MatrixPtr B = makeMatrix(n);
    MatrixPtr C = makeMatrix(n, 0.0);
    fillPattern(*A);
    fillPattern(*B);

    QSignalSpy spyCompleted(&mgr, &MatrixTaskManager::taskCompleted);
    QVERIFY(mgr.startTask(A, B, C, 2));
    QTRY_VERIFY_WITH_TIMEOUT(mgr.isRunning(), 1000);

    QTest::qWait(80);
    QVERIFY(mgr.setWorkerPaused(0, true));
    QVERIFY(mgr.isWorkerPaused(0));

    QTest::qWait(260);
    QCOMPARE(spyCompleted.count(), 0);
    QVERIFY(mgr.isRunning());

    QVERIFY(mgr.setWorkerPaused(0, false));
    QVERIFY(!mgr.isWorkerPaused(0));

    QTRY_COMPARE_WITH_TIMEOUT(spyCompleted.count(), 1, 20000);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestMatrixTaskManager tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_matrixtaskmanager.moc"
