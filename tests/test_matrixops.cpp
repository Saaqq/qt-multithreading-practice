#include <QtTest/QtTest>

#include <cmath>

#include "scenes/matrix/matrixmultiply.h"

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

class TestMatrixOps : public QObject
{
    Q_OBJECT

private slots:
    void multiplyBaseline_2x2();
    void multiplyRowSafe_outOfBounds();
    void multiplyBaseline_raggedMatrices();
};

void TestMatrixOps::multiplyBaseline_2x2()
{
    Matrix A{{1, 2}, {3, 4}};
    Matrix B{{5, 6}, {7, 8}};
    Matrix C{{0, 0}, {0, 0}};
    Matrix expected{{19, 22}, {43, 50}};

    std::string err;
    QVERIFY(MatrixOps::multiplyBaselineSafe(A, B, C, 2, 2, &err));
    QVERIFY2(err.empty(), err.c_str());
    QVERIFY(matricesAlmostEqual(C, expected));
}

void TestMatrixOps::multiplyRowSafe_outOfBounds()
{
    Matrix A{{1}};
    Matrix B{{1}};
    Matrix C{{0}};

    std::string err;
    QVERIFY(!MatrixOps::multiplyRowSafe(A, B, C, 2, 1, 1, &err));
    QVERIFY(!err.empty());
}

void TestMatrixOps::multiplyBaseline_raggedMatrices()
{
    // Ragged rows: should not crash; missing elements treated as 0.
    Matrix A{{1, 2}, {3}};
    Matrix B{{4, 5, 6}, {7}};
    Matrix C{{0, 0, 0}, {0, 0, 0}};

    std::string err;
    QVERIFY(MatrixOps::multiplyBaselineSafe(A, B, C, 3, 3, &err));
    QVERIFY2(err.empty(), err.c_str());

    // Expected (with missing treated as 0):
    // row0: j0 = 1*4 + 2*7 = 18, j1 = 1*5 + 2*0 = 5, j2 = 1*6 + 2*0 = 6
    // row1: j0 = 3*4 + 0*7 = 12, j1 = 3*5 = 15, j2 = 3*6 = 18
    Matrix expected{{18, 5, 6}, {12, 15, 18}};
    QVERIFY(matricesAlmostEqual(C, expected));
}

QTEST_APPLESS_MAIN(TestMatrixOps)

#include "test_matrixops.moc"
