#include <QtTest/QtTest>

#include "scenes/matrix/matrixvalidation.h"

class TestMatrixValidation : public QObject
{
    Q_OBJECT

private slots:
    void validateFull_passesForCorrectResult();
    void validateFull_failsForTamperedResult();
};

void TestMatrixValidation::validateFull_passesForCorrectResult()
{
    Matrix A{{1, 2}, {3, 4}};
    Matrix B{{5, 6}, {7, 8}};
    Matrix C{{19, 22}, {43, 50}};

    auto report = MatrixValidation::validateFull(A, B, C);
    QVERIFY(report.validated);
    QVERIFY(report.passed);
    QVERIFY(report.elapsedMs >= 0);
}

void TestMatrixValidation::validateFull_failsForTamperedResult()
{
    Matrix A{{1, 2}, {3, 4}};
    Matrix B{{5, 6}, {7, 8}};
    Matrix C{{19, 22}, {43, 999}};

    auto report = MatrixValidation::validateFull(A, B, C);
    QVERIFY(report.validated);
    QVERIFY(!report.passed);
    QVERIFY(report.mismatchRow >= 0);
    QVERIFY(report.mismatchCol >= 0);
}

QTEST_APPLESS_MAIN(TestMatrixValidation)

#include "test_matrixvalidation.moc"
